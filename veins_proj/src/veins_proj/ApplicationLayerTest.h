#pragma once

#include <map>
#include <string>

#include "veins_proj/veins_proj.h"
#include "veins/base/utils/Coord.h"
#include "veins/modules/application/ieee80211p/DemoBaseApplLayer.h"
#include "veins_proj/ApplicationLayerTestMessage_m.h"

namespace veins_proj {

/**
 * ApplicationLayerTest 是当前实验的核心应用层。
 *
 * 当前版本承担 4 类职责：
 * 1. 周期状态广播：
 *    各车周期发送“BSM 风格”的状态消息。
 * 2. 紧急事件广播：
 *    头车在预定时刻触发事件，并发送紧急告警。
 * 3. 简化 CACC 控制：
 *    后车利用“直接前车 + 头车”的状态做协同控制。
 * 4. 指标记录与可视化：
 *    记录 speed / gap / acceleration / emergency latency，并在紧急消息时画传播线。
 *
 * 这里不是重写 SUMO 的底层跟车模型，而是在 Veins 应用层上增加：
 * - 周期状态共享
 * - 紧急事件共享
 * - 基于 TraCI 的速度控制覆盖
 *
 * 当前采用的简化 CACC 控制律为：
 *
 *   d* = d0 + h * v
 *   e  = gap - d*
 *
 *   a_cmd =
 *       k_gap    * e
 *     + k_pred_v * (v_pred - v)
 *     + k_lead_v * (v_lead - v)
 *     + k_pred_a * a_pred
 *     + k_lead_a * a_lead
 *
 * 其中：
 * - d0 / h                  由 minCooperativeGap / desiredTimeHeadway 给出
 * - k_gap                   -> gapControlGain
 * - k_pred_v                -> predecessorSpeedGain
 * - k_lead_v                -> leaderSpeedGain
 * - k_pred_a                -> predecessorAccelerationGain
 * - k_lead_a                -> leaderAccelerationGain
 *
 * 随后把 a_cmd 在时间窗 T 上离散积分成目标速度：
 *
 *   v_target = v + a_cmd * T
 *
 * 再通过 TraCI 下发给 SUMO。
 */
class VEINS_PROJ_API ApplicationLayerTest : public veins::DemoBaseApplLayer {
public:
    void initialize(int stage) override;
    void finish() override;

protected:
    /**
     * 缓存某一辆远端车辆最近一次广播来的状态。
     *
     * 这不是历史轨迹，而是“最后一次收到的快照”。
     * 后车做 CACC 控制时，至少会查：
     * - 直接前车状态
     * - 头车状态
     */
    struct VehicleState {
        bool valid = false;
        veins::Coord position;
        std::string roadId;
        double lanePosition = -1;
        double speed = -1;
        double acceleration = 0;
        simtime_t timestamp = -1;
    };

    // ============================================================
    // 配置参数
    // ============================================================

    std::string leaderVehicleId;
    int platoonSize = 4;

    bool periodicStatusEnabled = false;
    bool emergencyWarningEnabled = false;

    // 是否显示 OMNeT++ / Qtenv 内置的消息飞点动画。
    bool allowBuiltinAnimations = false;

    // 是否在通信模式下更强地覆盖 SUMO 默认跟车控制。
    bool cooperativeControlOverridesCarFollowing = true;

    // TraCI Vehicle::setSpeedMode 的 bitset。
    int cooperativeSpeedMode = 30;

    simtime_t statusBroadcastInterval;

    // CACC 间距策略：d* = d0 + h * v
    double desiredTimeHeadway = 0.8;
    double minCooperativeGap = 4;

    // CACC 增益
    double gapControlGain = 0.18;
    double predecessorSpeedGain = 0.30;
    double leaderSpeedGain = 0.55;
    double predecessorAccelerationGain = 0.05;
    double leaderAccelerationGain = 0.25;

    // v_target = v + a_cmd * T 中的 T
    simtime_t cooperativeBrakeDuration;

    // 限制控制器输出，防止指令过激
    double maxCooperativeAcceleration = 2.5;
    double maxCooperativeDeceleration = 4.5;

    // 事件参数
    std::string eventRoadId;
    double eventTriggerPos = 800;
    simtime_t eventCooldown;
    simtime_t eventWarmupTime;
    simtime_t eventRepeatInterval;
    int eventRepeatCount = 3;
    double eventTargetSpeed = 10;
    simtime_t leaderBrakeDuration;
    simtime_t emergencyBrakeDuration;
    int emergencyBroadcastRepeatCount = 3;
    simtime_t emergencyBroadcastRepeatInterval;

    // 用于净车间距计算
    double vehicleLength = 5;

    // ============================================================
    // 角色与身份
    // ============================================================

    bool roleInitialized = false;
    bool vectorNamesInitialized = false;
    bool isPlatoonMember = false;
    bool isLeader = false;
    std::string vehicleId;
    std::string predecessorVehicleId;

    // ============================================================
    // 自消息
    // ============================================================

    cMessage* statusEvt = nullptr;
    cMessage* leaderEventEvt = nullptr;

    // ============================================================
    // 统计与状态
    // ============================================================

    int nextEventId = 0;
    int lastHandledEmergencyEventId = -1;

    int statusMessagesSent = 0;
    int statusMessagesReceived = 0;
    int emergencyWarningsSent = 0;
    int emergencyWarningsReceived = 0;

    double latencySum = 0;
    simtime_t lastEmergencyEventAt = -1;
    int triggeredEventCount = 0;

    int currentSubscribedServiceId = -1;

    // ============================================================
    // 输出向量
    // ============================================================

    cOutVector speedVector;
    cOutVector gapVector;
    cOutVector accelerationVector;
    cOutVector latencyVector;

    veins::AnnotationManager::Group* visualizationGroup = nullptr;

    // ============================================================
    // 共享状态
    // ============================================================

    /**
     * 所有车辆共享的“累计行驶距离表”。
     *
     * key   = 车辆 ID，例如 car0 / car1
     * value = 当前累计行驶距离
     *
     * 用途：
     *   gap = predecessorDistance - selfDistance - vehicleLength
     */
    static std::map<std::string, double> distanceByVehicle;

    /**
     * 本车缓存到的远端车辆最近状态。
     *
     * latestStates["car0"] 可能表示头车最近一次广播状态；
     * latestStates["car1"] 可能表示本车直接前车最近一次广播状态。
     */
    std::map<std::string, VehicleState> latestStates;

    // 用于估计本车加速度
    double lastOwnSpeedForBroadcast = -1;
    simtime_t lastOwnSpeedSampleAt = -1;

protected:
    // ============================================================
    // Veins / OMNeT++ 回调入口
    // ============================================================

    void onWSM(veins::BaseFrame1609_4* wsm) override;
    void onWSA(veins::DemoServiceAdvertisment* wsa) override;
    void handleSelfMsg(cMessage* msg) override;
    void handlePositionUpdate(cObject* obj) override;

    // ============================================================
    // 角色识别
    // ============================================================

    void initializeRole();
    std::string makePredecessorVehicleId() const;
    int extractVehicleIndex(const std::string& id) const;

    // ============================================================
    // 发送逻辑
    // ============================================================

    void broadcastPeriodicStatus();
    void maybeTriggerLeaderEvent();
    void triggerLeaderEvent();
    void broadcastEmergencyWarning();

    // ============================================================
    // 接收逻辑
    // ============================================================

    void handleStatusMessage(const ApplicationLayerTestMessage* wsm);
    void handleEmergencyWarning(const ApplicationLayerTestMessage* wsm);

    // ============================================================
    // CACC 核心计算
    // ============================================================

    void maybeApplyCooperativeControl();
    double computeDesiredGap(double currentSpeed) const;
    double computeCaccCommandAcceleration(
        double currentGap,
        double currentSpeed,
        const VehicleState& predecessorState,
        const VehicleState& leaderState
    ) const;
    double clampCommandedAcceleration(double commandedAcceleration) const;

    // ============================================================
    // 辅助计算
    // ============================================================

    double computeCurrentGap() const;
    double estimateOwnAcceleration(double currentSpeed);

    // ============================================================
    // 可视化与结果记录
    // ============================================================

    void setVehicleColor(uint8_t red, uint8_t green, uint8_t blue);
    void visualizeEmergencyBroadcast(int eventId);
    void visualizeEmergencyReception(const ApplicationLayerTestMessage* wsm);
    void updateMotionMetrics();
};

} // namespace veins_proj
