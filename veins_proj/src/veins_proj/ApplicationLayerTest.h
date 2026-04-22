#pragma once

// 引入 std::map。
// std::map 是 C++ 标准库中的“键 -> 值”有序关联容器。
// 当前文件用它保存 latestStates：
// - key：车辆 ID，例如 "car0"、"car1"
// - value：该车辆最近一次通过 BSM 广播出来的状态
#include <map>

// 引入 std::string。
// 车辆 ID、道路 ID 都用 std::string 表示。
#include <string>

// 引入当前项目自定义 BSM 的生成头文件。
// OMNeT++ 会把 PlatoonSafetyMessage.msg 编译生成 PlatoonSafetyMessage_m.h。
// 这个消息类继承 Veins 的 DemoSafetyMessage，因此会进入 onBSM(...) 回调。
#include "veins_proj/PlatoonSafetyMessage_m.h"

// 引入当前子项目的导出宏。
// VEINS_PROJ_API 用于 Windows/Linux 动态库符号导入导出兼容。
#include "veins_proj/veins_proj.h"

// 引入 Veins 坐标/向量类型 Coord。
// Coord 既可表示位置，也可表示速度向量。
#include "veins/base/utils/Coord.h"

// 引入 Veins 示例应用层基类。
// DemoBaseApplLayer 提供：
// - onBSM/onWSM/onWSA 等通信回调入口
// - mobility、traciVehicle、mac、annotations 等常用接口
// - populateWSM、sendDown、sendDelayedDown 等发包辅助函数
#include "veins/modules/application/ieee80211p/DemoBaseApplLayer.h"

// 打开当前项目命名空间。
// 命名空间可以避免类名和其他库冲突。
namespace veins_proj {

/**
 * ApplicationLayerTest
 *
 * 当前项目的应用层控制器。
 *
 * 当前实验是一个 5 车队列 BSM-CACC 对比实验：
 * - car0 是头车
 * - car1 ~ car4 是后车
 * - NoComm：不启用周期 BSM，后车主要受 SUMO 原始跟车模型影响
 * - WithBSM：启用周期 BSM，后车根据直接前车 BSM 执行 CACC
 *
 * 可以按下面几层理解这个类：
 *
 * 1. 配置层
 *    参数来自 ApplicationLayerTest.ned 和 omnetpp.ini。
 *
 * 2. 通信层
 *    broadcastPeriodicStatus() 周期发送 PlatoonSafetyMessage。
 *    onBSM() 接收 PlatoonSafetyMessage 并更新 latestStates。
 *
 * 3. 状态层
 *    latestStates 缓存“其他车最近一次 BSM 状态”。
 *
 * 4. 控制层
 *    头车执行分段加速度曲线。
 *    后车根据直接前车的 BSM 计算 CACC 命令加速度。
 *
 * 5. 记录层
 *    速度、加速度、车间距、间距误差、BSM 时延、BSM 丢包都会写入 .vec/.sca。
 */
class VEINS_PROJ_API ApplicationLayerTest : public veins::DemoBaseApplLayer {
public:
    // OMNeT++ 初始化函数。
    // 用于读取参数、创建定时器、关闭内置动画等。
    void initialize(int stage) override;

    // OMNeT++ 结束函数。
    // 用于记录 scalar 统计量，并释放自消息。
    void finish() override;

protected:
    /**
     * RemoteVehicleState
     *
     * 本车缓存的“某一辆远端车最近一次 BSM 状态”。
     *
     * 运行时 latestStates 大致长这样：
     *
     * latestStates = {
     *     "car0": {
     *         valid: true,
     *         lastSequenceNumber: 128,
     *         position: Coord(...),
     *         roadId: "E0",
     *         lanePosition: 351.5,
     *         routeProgress: 351.5,
     *         speed: 26.2,
     *         acceleration: 0.125,
     *         timestamp: 35.0s
     *     },
     *     "car1": { ... }
     * }
     *
     * 注意：
     * - 它只保存最新一包 BSM，不保存完整历史轨迹。
     * - 当前 CACC 只读取直接前车 predecessorVehicleId 对应的状态。
     */
    struct RemoteVehicleState {
        // 这条状态是否已经被真实 BSM 填充过。
        bool valid = false;

        // 最近一次收到的该发送者 BSM 序号。
        // 用于估计丢包：如果序号跳跃，就说明中间有包没收到。
        int lastSequenceNumber = -1;

        // 发送者位置。
        veins::Coord position;

        // 发送者所在道路 ID。
        std::string roadId;

        // 发送者在当前车道上的纵向位置。
        double lanePosition = -1;

        // 发送者路线进度。
        // 当前用于计算净车间距。
        double routeProgress = -1;

        // 发送者速度标量，单位 m/s。
        double speed = -1;

        // 发送者估计加速度，单位 m/s^2。
        double acceleration = 0;

        // 本车收到该状态时的仿真时刻。
        simtime_t timestamp = -1;
    };

    // ============================================================
    // 配置层：从 NED / omnetpp.ini 读取的参数
    // ============================================================

    // 头车 ID，当前默认是 "car0"。
    std::string leaderVehicleId;

    // 车队车辆数量。当前实验是 5。
    int platoonSize = 5;

    // 是否启用周期 BSM。
    // NoComm=false，WithBSM=true。
    bool periodicStatusEnabled = false;

    // 是否允许 OMNeT++ Qtenv 内置消息动画。
    bool allowBuiltinAnimations = false;

    // BSM 发送周期。
    simtime_t statusBroadcastInterval;

    // CACC 控制周期。
    simtime_t caccControlInterval;

    // 期望时间头距 h。
    double desiredTimeHeadway = 0.6;

    // 最小静态净间距 d0。
    double minCooperativeGap = 2.0;

    // 间距误差增益 k_gap。
    double gapControlGain = 0.45;

    // 直接前车速度误差增益 k_speed。
    double predecessorSpeedGain = 0.25;

    // 头车加速度噪声标准差。
    double leaderAccelerationNoiseStd = 0.01;

    // 人工 BSM 丢包概率。
    double bsmDropProbability = 0.0;

    // 人工 BSM 额外延迟。
    simtime_t bsmExtraDelay;

    // 车辆长度，用于净车间距计算。
    double vehicleLength = 5.0;

    // ============================================================
    // 角色层：当前模块对应哪辆车
    // ============================================================

    // 是否已经完成车辆身份识别。
    bool roleInitialized = false;

    // 输出向量名字是否已经设置。
    bool vectorNamesInitialized = false;

    // 当前车辆是否是头车。
    bool isLeader = false;

    // 当前车辆 ID，例如 "car2"。
    std::string vehicleId;

    // 当前车辆的直接前车 ID，例如 car2 的前车是 car1。
    std::string predecessorVehicleId;

    // ============================================================
    // 定时器层：OMNeT++ 自消息
    // ============================================================

    // 周期 BSM 发送定时器。
    cMessage* statusEvt = nullptr;

    // 周期控制定时器。
    // 头车用它执行加速度曲线，后车用它执行 CACC。
    cMessage* caccControlEvt = nullptr;

    // ============================================================
    // 通信统计层
    // ============================================================

    // 本车生成的 BSM 数量。
    int statusMessagesSent = 0;

    // 本车收到的 BSM 数量。
    int statusMessagesReceived = 0;

    // 本车发现的 BSM 丢包数量。
    int statusPacketLossCount = 0;

    // BSM 时延累加值，用于 finish 时计算平均时延。
    double statusLatencySum = 0;

    // 本车下一条 BSM 序号。
    int nextStatusSequenceNumber = 0;

    // WSA 兼容状态。
    // 当前实验不依赖 WSA，但保留 Veins 示例应用的结构。
    int currentSubscribedServiceId = -1;

    // ============================================================
    // 输出向量层
    // ============================================================

    cOutVector speedVector;
    cOutVector gapVector;
    cOutVector accelerationVector;
    cOutVector spacingErrorVector;
    cOutVector statusLatencyVector;
    cOutVector statusPacketLossVector;

    // ============================================================
    // 本车状态和远端状态缓存
    // ============================================================

    // 本车初始车道位置。
    // routeProgress = initialLanePosition + distanceTravelled。
    double initialLanePosition = 0;

    // initialLanePosition 是否已经读取。
    bool initialLanePositionKnown = false;

    // 其他车辆最近一次 BSM 状态缓存。
    std::map<std::string, RemoteVehicleState> latestStates;

    // 有限差分估算本车加速度所需的上一次速度。
    double lastOwnSpeedForBroadcast = -1;

    // 有限差分估算本车加速度所需的上一次采样时刻。
    simtime_t lastOwnSpeedSampleAt = -1;

    // 最近一次应用层命令加速度。
    // 注意：这是控制器输出，不一定等于 SUMO 底层实际加速度。
    double lastCommandedAcceleration = 0;

protected:
    // ============================================================
    // OMNeT++ / Veins 回调入口
    // ============================================================

    void onBSM(veins::DemoSafetyMessage* bsm) override;
    void onWSA(veins::DemoServiceAdvertisment* wsa) override;
    void handleSelfMsg(cMessage* msg) override;
    void handlePositionUpdate(cObject* obj) override;

    // ============================================================
    // 车辆身份识别
    // ============================================================

    void initializeRole();
    std::string makePredecessorVehicleId() const;
    int extractVehicleIndex(const std::string& id) const;

    // ============================================================
    // BSM 通信
    // ============================================================

    void broadcastPeriodicStatus();
    void handleStatusMessage(const PlatoonSafetyMessage* bsm);

    // ============================================================
    // 头车控制
    // ============================================================

    double leaderBaseAcceleration(simtime_t time) const;
    void applyLeaderControl();

    // ============================================================
    // 后车 CACC 控制
    // ============================================================

    void maybeApplyCooperativeControl();
    double computeDesiredGap(double currentSpeed) const;
    double computeCaccCommandAcceleration(
        double currentGap,
        double currentSpeed,
        const RemoteVehicleState& predecessorState) const;

    // ============================================================
    // 运动学辅助计算
    // ============================================================

    double computeCurrentGap() const;
    double computeOwnRouteProgress() const;
    double estimateOwnAcceleration(double currentSpeed);

    // ============================================================
    // 可视化和结果记录
    // ============================================================

    void setVehicleColor(uint8_t red, uint8_t green, uint8_t blue);
    void updateMotionMetrics();
};

} // namespace veins_proj
