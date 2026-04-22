// 引入当前类自己的头文件。
// 头文件里声明了 ApplicationLayerTest 类、成员变量、成员函数和内部结构体。
// C++ 工程里常见的组织方式是：
// - .h 文件负责“声明”：告诉编译器有哪些类、函数、变量。
// - .cc 文件负责“实现”：写出这些函数具体怎么运行。
#include "veins_proj/ApplicationLayerTest.h"

// 引入 <algorithm>。
// 当前文件会使用 std::max 和 std::min 做上下界裁剪：
// - 速度不能低于 0
// - 速度不能超过 SUMO 中车辆类型允许的最大速度
#include <algorithm>

// using namespace veins 的作用：
// 后面可以直接写 TraCIColor、Channel、DemoSafetyMessage 等 Veins 类型，
// 不必每次都写 veins::TraCIColor、veins::Channel。
using namespace veins;

// using namespace veins_proj 的作用：
// 后面可以直接写 ApplicationLayerTest、PlatoonSafetyMessage，
// 不必每次都写 veins_proj::ApplicationLayerTest。
using namespace veins_proj;

// OMNeT++ 模块注册宏。
// NED 文件里写了：
//   @class(veins_proj::ApplicationLayerTest);
// 但 OMNeT++ 运行时还需要通过 Define_Module 找到这个 C++ 类。
// 如果没有这一行，仿真启动时会报“找不到模块类”一类的错误。
Define_Module(veins_proj::ApplicationLayerTest);

// initialize 是 OMNeT++ 模块生命周期里的初始化函数。
// stage 表示初始化阶段。Veins/OMNeT++ 可能分多轮初始化模块：
// - 基类先准备 mobility、TraCI、MAC 等接口
// - 应用层再读取自己的参数、创建定时器
void ApplicationLayerTest::initialize(int stage)
{
    // 必须先调用父类 DemoBaseApplLayer::initialize(stage)。
    // 父类会准备很多本文件后面要用的接口，例如：
    // - mobility：车辆移动模块，可读取 SUMO 车辆 ID
    // - traciVehicle：当前车辆的 TraCI 控制接口，可 setSpeed、setColor
    // - mac：802.11p MAC 层接口
    // - annotations：Qtenv/SUMO 可视化标注接口
    // - curPosition、curSpeed 等基础状态
    DemoBaseApplLayer::initialize(stage);

    // 当前应用层只在 stage 0 读取参数和创建自消息。
    // 其他 stage 直接返回，避免重复创建定时器。
    if (stage != 0) {
        return;
    }

    // 从 NED / omnetpp.ini 读取头车 ID。
    // par("leaderVehicleId") 返回 OMNeT++ 参数对象，
    // stdstringValue() 把它转成 C++ 的 std::string。
    leaderVehicleId = par("leaderVehicleId").stdstringValue();

    // 读取车队车辆数量。当前场景是 5 辆车：car0 到 car4。
    platoonSize = par("platoonSize");

    // 是否启用周期 BSM。
    // NoComm 配置里为 false，WithBSM 配置里为 true。
    periodicStatusEnabled = par("periodicStatusEnabled").boolValue();

    // 是否允许 OMNeT++ Qtenv 的内置包动画。
    // false 时可以减少周期 BSM 在界面上的动画干扰。
    allowBuiltinAnimations = par("allowBuiltinAnimations").boolValue();

    // 周期 BSM 发送间隔。
    // 当前实验使用 0.01s，也就是 100 Hz 状态广播。
    statusBroadcastInterval = par("statusBroadcastInterval");

    // CACC 控制周期。
    // 头车和后车都由这个周期定时执行控制。
    caccControlInterval = par("caccControlInterval");

    // CACC 控制参数。
    // desiredTimeHeadway：期望时间头距 h，单位秒。
    // minCooperativeGap：最小静态净间距 d0，单位米。
    // gapControlGain：间距误差增益 k_gap。
    // predecessorSpeedGain：直接前车速度误差增益 k_speed。
    desiredTimeHeadway = par("desiredTimeHeadway").doubleValue();
    minCooperativeGap = par("minCooperativeGap").doubleValue();
    gapControlGain = par("gapControlGain").doubleValue();
    predecessorSpeedGain = par("predecessorSpeedGain").doubleValue();

    // 头车加速度噪声标准差。
    // 它会叠加到分段加速度曲线上，让头车运动不是完全数学理想曲线。
    leaderAccelerationNoiseStd = par("leaderAccelerationNoiseStd").doubleValue();

    // 人工 BSM 丢包概率。
    // 这是应用层主动丢弃生成好的 BSM，用于做通信质量实验。
    bsmDropProbability = par("bsmDropProbability").doubleValue();

    // 人工 BSM 额外发送延迟。
    // 如果大于 0，就不立即 sendDown，而是 sendDelayedDown。
    bsmExtraDelay = par("bsmExtraDelay");

    // 车辆长度，用于计算净车间距：
    // gap = 前车路线进度 - 本车路线进度 - vehicleLength
    vehicleLength = par("vehicleLength").doubleValue();

    // 如果关闭内置动画，就告诉 OMNeT++ 系统模块不要显示内置消息动画。
    // 注意：这只影响 Qtenv 动画表现，不会关闭真实的包发送和接收事件。
    if (!allowBuiltinAnimations) {
        cModule* systemModule = getSimulation()->getSystemModule();
        if (systemModule) {
            systemModule->setBuiltinAnimationsAllowed(false);
        }
    }

    // 创建周期 BSM 定时器。
    // cMessage 作为“自消息”使用时，不代表网络包，
    // 而是让当前模块在未来某个仿真时刻重新被唤醒。
    statusEvt = new cMessage("periodicStatus");

    // 创建 CACC 控制定时器。
    // 头车用它执行分段加速度曲线；后车用它执行 CACC 控制律。
    caccControlEvt = new cMessage("caccControl");
}

// finish 会在仿真结束时由 OMNeT++ 自动调用。
// 这里主要做两件事：
// - 把通信统计写成 scalar，方便后处理脚本读取
// - 删除 initialize 中 new 出来的自消息，避免内存泄漏
void ApplicationLayerTest::finish()
{
    // 记录本车生成的 BSM 数量。
    // 注意：当前代码在人工丢包判断前就加一，所以这个值表示“应用层生成数”。
    recordScalar("statusMessagesSent", statusMessagesSent);

    // 记录本车收到的 BSM 数量。
    recordScalar("statusMessagesReceived", statusMessagesReceived);

    // 记录根据 sequenceNumber 缺口估计出的丢包数量。
    recordScalar("statusPacketLossCount", statusPacketLossCount);

    // 如果收到过 BSM，则记录平均 BSM 时延。
    // 时延 = 接收仿真时刻 - 消息中携带的发送仿真时刻。
    if (statusMessagesReceived > 0) {
        recordScalar("meanStatusLatency", statusLatencySum / statusMessagesReceived);
    }

    // cancelAndDelete 的含义：
    // - 如果消息还排在事件队列里，先取消
    // - 然后 delete 释放内存
    cancelAndDelete(statusEvt);
    statusEvt = nullptr;

    cancelAndDelete(caccControlEvt);
    caccControlEvt = nullptr;

    // 保留父类 finish 的清理逻辑。
    DemoBaseApplLayer::finish();
}

// initializeRole 负责把当前 OMNeT++ node 识别成具体 SUMO 车辆。
// 例如：
// - Scenario.node[0] 可能对应 car0
// - Scenario.node[1] 可能对应 car1
// 这个映射必须等 mobility 可用后才能读取。
void ApplicationLayerTest::initializeRole()
{
    // 如果已经初始化过角色，或者 mobility 还不可用，就直接返回。
    if (roleInitialized || !mobility) {
        return;
    }

    // 从 Veins mobility 模块读取 SUMO 车辆 ID，例如 "car0"。
    vehicleId = mobility->getExternalId();

    // 判断本车是不是头车。
    isLeader = (vehicleId == leaderVehicleId);

    // 根据 carN 编号推断直接前车。
    // car0 没有前车；car3 的前车是 car2。
    predecessorVehicleId = makePredecessorVehicleId();

    // 标记角色初始化完成，避免后续重复执行。
    roleInitialized = true;

    // 记录车辆初始 lanePosition。
    // 因为 SUMO 的 getDistanceTravelled() 是从车辆插入后累计的行驶距离，
    // 如果车辆一开始 departPos 不同，单独使用 getDistanceTravelled 会丢失初始间距。
    // 所以当前代码使用：
    // routeProgress = initialLanePosition + distanceTravelled
    if (traciVehicle && !initialLanePositionKnown) {
        initialLanePosition = traciVehicle->getLanePosition();
        initialLanePositionKnown = true;
    }

    // WithBSM 模式下，后车需要让应用层 CACC 的 setSpeed 直接生效，
    // 因此将 SUMO speedMode 设为 0，弱化 SUMO 自身安全检查对 setSpeed 的覆盖。
    // NoComm 模式 periodicStatusEnabled=false，所以普通后车不会进入这段。
    if (periodicStatusEnabled && traciVehicle) {
        traciVehicle->setSpeedMode(0);
    }

    // 头车无论 NoComm 还是 WithBSM 都由本应用层的加速度曲线控制，
    // 因此头车也设置 speedMode=0。
    if (isLeader && traciVehicle) {
        traciVehicle->setSpeedMode(0);
    }

    // 给输出向量命名。
    // 这些名字会写进 .vec 文件，后处理脚本按名字读取。
    if (!vectorNamesInitialized) {
        speedVector.setName(("speed_" + vehicleId).c_str());
        gapVector.setName(("gap_" + vehicleId).c_str());
        accelerationVector.setName(("acceleration_" + vehicleId).c_str());
        spacingErrorVector.setName(("spacingError_" + vehicleId).c_str());
        statusLatencyVector.setName(("statusLatency_" + vehicleId).c_str());
        statusPacketLossVector.setName(("statusPacketLoss_" + vehicleId).c_str());
        vectorNamesInitialized = true;
    }

    // 如果启用 BSM，则启动周期 BSM 定时器。
    // uniform(0, interval) 加入初始随机抖动，避免所有车辆在同一时刻同时发包。
    if (periodicStatusEnabled && statusEvt && !statusEvt->isScheduled()) {
        scheduleAt(simTime() + uniform(0, statusBroadcastInterval.dbl()), statusEvt);
    }

    // 头车总是需要控制定时器。
    // 后车只有在 WithBSM 中才需要 CACC 控制定时器。
    if ((isLeader || periodicStatusEnabled) && caccControlEvt && !caccControlEvt->isScheduled()) {
        scheduleAt(simTime(), caccControlEvt);
    }

    // 初始车辆颜色设为蓝色。
    setVehicleColor(80, 80, 255);
}

// 根据当前车辆 ID 推断直接前车 ID。
// 输入例子：
// - vehicleId = "car0" -> 返回 ""
// - vehicleId = "car1" -> 返回 "car0"
// - vehicleId = "car4" -> 返回 "car3"
std::string ApplicationLayerTest::makePredecessorVehicleId() const
{
    const int vehicleIndex = extractVehicleIndex(vehicleId);
    if (vehicleIndex <= 0) {
        return "";
    }
    return "car" + std::to_string(vehicleIndex - 1);
}

// 从 "carN" 字符串中解析出 N。
// 例如：
// - "car0" -> 0
// - "car12" -> 12
// - "bg001" -> -1
int ApplicationLayerTest::extractVehicleIndex(const std::string& id) const
{
    // rfind("car", 0) 表示检查字符串是否以 "car" 开头。
    if (id.rfind("car", 0) != 0) {
        return -1;
    }

    try {
        // substr(3) 跳过前三个字符 "car"，剩下的部分应是数字。
        return std::stoi(id.substr(3));
    }
    catch (...) {
        // 如果字符串不能转换成整数，就返回 -1。
        return -1;
    }
}

// 周期发送一条 PlatoonSafetyMessage。
// 它继承自 Veins 的 DemoSafetyMessage，因此会走 BSM 接收入口 onBSM(...)。
// 当前实验已经不使用 WSM 紧急消息，全部通信统计和 CACC 控制都基于 BSM。
void ApplicationLayerTest::broadcastPeriodicStatus()
{
    // 没有 TraCI 接口或角色还未识别时，不发送。
    if (!traciVehicle || !roleInitialized) {
        return;
    }

    // 创建一条自定义 BSM。
    // OMNeT++ 消息对象通常用 new 创建，发送后由仿真内核接管生命周期。
    auto* bsm = new PlatoonSafetyMessage();

    // 调用 Veins 基类工具函数填充 1609.4/802.11p 通用字段。
    // 例如信道、优先级、包长度等。
    populateWSM(bsm);

    // 写入发送车辆 ID，例如 car2。
    bsm->setSenderExternalId(vehicleId.c_str());

    // 写入当前位置。senderPos 是 DemoSafetyMessage 自带字段。
    bsm->setSenderPos(curPosition);

    // 写入当前速度向量。senderSpeed 也是 DemoSafetyMessage 自带字段。
    bsm->setSenderSpeed(curSpeed);

    // 写入道路 ID 和车道内位置，方便调试和后续扩展。
    bsm->setSenderRoadId(traciVehicle->getRoadId().c_str());
    bsm->setSenderLanePosition(traciVehicle->getLanePosition());

    // 写入路线进度。后车用这个值计算净车间距。
    bsm->setSenderRouteProgress(computeOwnRouteProgress());

    // 写入估计加速度。当前 CACC 控制公式暂时没有使用它，
    // 但它对结果分析、后续扩展到更完整 CACC 公式有用。
    bsm->setSenderAcceleration(estimateOwnAcceleration(traciVehicle->getSpeed()));

    // 写入发送时间，用于接收端计算 BSM 时延。
    bsm->setSendTime(simTime().dbl());

    // 写入递增序号，用于接收端估计丢包。
    bsm->setSequenceNumber(nextStatusSequenceNumber++);

    // 统计“应用层生成的 BSM 数量”。
    statusMessagesSent++;

    // 人工丢包逻辑。
    // 如果随机数小于 bsmDropProbability，这个包在应用层直接 delete，
    // 不会进入 MAC/PHY，也不会被任何车辆接收到。
    if (bsmDropProbability > 0 && uniform(0, 1) < bsmDropProbability) {
        delete bsm;
        return;
    }

    // 人工额外延迟。
    // bsmExtraDelay = 0 时立即发送；大于 0 时延迟发送。
    if (bsmExtraDelay > SIMTIME_ZERO) {
        sendDelayedDown(bsm, bsmExtraDelay);
    }
    else {
        sendDown(bsm);
    }
}

// 头车基础加速度曲线。
// 这里不是“随机急刹车”，而是一条分段加速度输入：
// - 前 10 秒预热，保持 0 加速度
// - 后面依次进行弱加速、弱减速、中等加速、中等减速、强加速、强减速
// 这样更适合观察 CACC 对不同扰动强度的跟随效果。
double ApplicationLayerTest::leaderBaseAcceleration(simtime_t time) const
{
    const double t = time.dbl();
    if (t < 10) return 0.0;
    if (t < 42) return 0.125;
    if (t < 52) return 0.0;
    if (t < 84) return -0.125;
    if (t < 94) return 0.0;
    if (t < 110) return 0.25;
    if (t < 125) return 0.0;
    if (t < 141) return -0.25;
    if (t < 151) return 0.0;
    if (t < 159) return 0.5;
    if (t < 179) return 0.0;
    if (t < 187) return -0.5;
    if (t < 197) return 0.0;
    if (t < 201) return 1.0;
    if (t < 221) return 0.0;
    if (t < 225) return -1.0;
    return 0.0;
}

// 头车控制函数。
// 头车不依赖 BSM，也不跟随别人，而是按 leaderBaseAcceleration 给出的加速度曲线运行。
void ApplicationLayerTest::applyLeaderControl()
{
    if (!traciVehicle) {
        return;
    }

    // 读取当前仿真时刻对应的基础加速度。
    double commandedAcceleration = leaderBaseAcceleration(simTime());

    // 如果配置了噪声，就叠加一个正态分布噪声。
    // normal(mean, stddev) 是 OMNeT++ 随机函数。
    if (leaderAccelerationNoiseStd > 0) {
        commandedAcceleration += normal(0, leaderAccelerationNoiseStd);
    }

    // 保存最近一次应用层命令加速度，后续写入 acceleration 向量。
    lastCommandedAcceleration = commandedAcceleration;

    // 离散积分：
    // targetSpeed = currentSpeed + acceleration * dt
    // 然后裁剪到 [0, maxSpeed]。
    const double targetSpeed = std::max(
        0.0,
        std::min(traciVehicle->getSpeed() + commandedAcceleration * caccControlInterval.dbl(), traciVehicle->getMaxSpeed()));

    // 直接设置头车速度。
    // 因为头车 speedMode 已经设为 0，所以这个命令能更直接地落到 SUMO 车辆上。
    traciVehicle->setSpeed(targetSpeed);

    // 用颜色表示当前头车命令：
    // - 红色：加速
    // - 绿色：减速
    // - 白色：匀速
    if (commandedAcceleration > 0.01) {
        setVehicleColor(255, 0, 0);
    }
    else if (commandedAcceleration < -0.01) {
        setVehicleColor(0, 255, 0);
    }
    else {
        setVehicleColor(255, 255, 255);
    }
}

// 处理收到的 BSM。
// 这个函数只负责“更新通信状态缓存”和“记录通信指标”，不直接下发控制。
// 实际 CACC 控制由 caccControlEvt 周期触发。
void ApplicationLayerTest::handleStatusMessage(const PlatoonSafetyMessage* bsm)
{
    // 忽略自己收到自己的广播。
    if (bsm->getSenderExternalId() == vehicleId) {
        return;
    }

    // latestStates 是一个 map：
    // - key：发送者车辆 ID，例如 "car1"
    // - value：该车辆最近一次 BSM 状态
    // 如果 key 不存在，operator[] 会自动创建一个默认 RemoteVehicleState。
    RemoteVehicleState& state = latestStates[bsm->getSenderExternalId()];

    // 计算并记录 BSM 单包时延。
    const double latency = simTime().dbl() - bsm->getSendTime();
    statusLatencySum += latency;
    statusLatencyVector.record(latency);

    // 丢包统计基于同一发送者的 sequenceNumber 缺口。
    // 例子：
    // - 上次收到 car1 的 sequenceNumber = 10
    // - 本次收到 car1 的 sequenceNumber = 13
    // - 那么 11 和 12 没收到，估计 missingCount = 2
    //
    // 注意：这里记录的丢包时刻是“发现缺口的接收时刻”，
    // 不是丢失包真正发送的时刻。
    if (state.valid && state.lastSequenceNumber >= 0) {
        const int missingCount = bsm->getSequenceNumber() - state.lastSequenceNumber - 1;
        if (missingCount > 0) {
            statusPacketLossCount += missingCount;
            for (int i = 0; i < missingCount; ++i) {
                statusPacketLossVector.record(1.0);
            }
        }
    }

    // 用本次 BSM 刷新远端车辆状态。
    state.valid = true;
    state.lastSequenceNumber = bsm->getSequenceNumber();
    state.position = bsm->getSenderPos();
    state.roadId = bsm->getSenderRoadId();
    state.lanePosition = bsm->getSenderLanePosition();
    state.routeProgress = bsm->getSenderRouteProgress();
    state.speed = bsm->getSenderSpeed().length();
    state.acceleration = bsm->getSenderAcceleration();
    state.timestamp = simTime();

    // 统计收到的 BSM 数量。
    statusMessagesReceived++;
}

// 后车 CACC 控制入口。
// 当前版本只使用“直接前车”的 BSM，不使用头车 BSM。
// 这意味着：
// - car1 根据 car0 控制
// - car2 根据 car1 控制
// - car3 根据 car2 控制
// - car4 根据 car3 控制
void ApplicationLayerTest::maybeApplyCooperativeControl()
{
    // 没有 TraCI 接口或本车没有前车时，不做 CACC。
    if (!traciVehicle || predecessorVehicleId.empty()) {
        return;
    }

    // 查找直接前车最近一次 BSM。
    auto predecessorIt = latestStates.find(predecessorVehicleId);

    // 如果还没收到前车 BSM，就没有足够信息做 CACC。
    if (predecessorIt == latestStates.end() || !predecessorIt->second.valid) {
        return;
    }

    // 当前本车速度。
    const double currentSpeed = traciVehicle->getSpeed();

    // 当前净车间距。
    const double currentGap = computeCurrentGap();
    if (currentGap < 0) {
        return;
    }

    // 根据 CACC 公式计算命令加速度。
    double commandedAcceleration = computeCaccCommandAcceleration(
        currentGap,
        currentSpeed,
        predecessorIt->second);

    // 保存命令加速度，供结果记录使用。
    lastCommandedAcceleration = commandedAcceleration;

    // 把加速度转换成下一控制周期的目标速度。
    const double targetSpeedUnclamped = currentSpeed + commandedAcceleration * caccControlInterval.dbl();
    const double maxSpeed = traciVehicle->getMaxSpeed();
    const double targetSpeed = std::max(0.0, std::min(targetSpeedUnclamped, maxSpeed));

    // 直接下发速度。
    // WithBSM 模式下 follower speedMode=0，因此应用层 CACC 对车辆运动有更强控制权。
    traciVehicle->setSpeed(targetSpeed);

    // 用颜色表示当前后车命令：
    // - 红色：CACC 要求加速
    // - 绿色：CACC 要求减速
    // - 白色：接近匀速
    if (commandedAcceleration > 0.01) {
        setVehicleColor(255, 0, 0);
    }
    else if (commandedAcceleration < -0.01) {
        setVehicleColor(0, 255, 0);
    }
    else {
        setVehicleColor(255, 255, 255);
    }
}

// 计算期望净车间距。
// 公式：
//   desiredGap = d0 + h * v
// 其中：
// - d0 = minCooperativeGap，最小静态间距
// - h = desiredTimeHeadway，期望时间头距
// - v = currentSpeed，本车当前速度
double ApplicationLayerTest::computeDesiredGap(double currentSpeed) const
{
    return minCooperativeGap + desiredTimeHeadway * std::max(0.0, currentSpeed);
}

// 计算 CACC 命令加速度。
//
// 当前公式：
//   desiredGap = d0 + h * v_i
//   gapError = gap - desiredGap
//   relativeSpeed = v_predecessor - v_i
//
//   a_cmd =
//     (k_gap * gapError + k_speed * relativeSpeed)
//     / (k_speed * h + dt)
//
// 直观理解：
// - gapError > 0：实际间距大于期望间距，后车应加速追近
// - gapError < 0：实际间距小于期望间距，后车应减速拉开
// - relativeSpeed > 0：前车比本车快，后车可以加速
// - relativeSpeed < 0：前车比本车慢，后车应减速
double ApplicationLayerTest::computeCaccCommandAcceleration(
    double currentGap,
    double currentSpeed,
    const RemoteVehicleState& predecessorState) const
{
    const double desiredGap = computeDesiredGap(currentSpeed);
    const double gapError = currentGap - desiredGap;
    const double relativeSpeed = predecessorState.speed - currentSpeed;

    return (gapControlGain * gapError + predecessorSpeedGain * relativeSpeed)
        / (predecessorSpeedGain * desiredTimeHeadway + caccControlInterval.dbl());
}

// 计算当前本车与直接前车之间的净车间距。
// 当前场景是一条长直道，同一车队车辆沿同一路线行驶，
// 因此可用 routeProgress 差值估算纵向车间距。
double ApplicationLayerTest::computeCurrentGap() const
{
    if (!traciVehicle || predecessorVehicleId.empty()) {
        return -1;
    }

    auto predecessorIt = latestStates.find(predecessorVehicleId);
    if (predecessorIt == latestStates.end() || !predecessorIt->second.valid) {
        return -1;
    }

    const double predecessorRouteProgress = predecessorIt->second.routeProgress;
    const double selfRouteProgress = computeOwnRouteProgress();
    if (predecessorRouteProgress < 0 || selfRouteProgress < 0) {
        return -1;
    }

    // 净车间距 = 前车前进进度 - 本车前进进度 - 车辆长度。
    return predecessorRouteProgress - selfRouteProgress - vehicleLength;
}

// 计算本车路线进度。
// 为什么不直接使用 getDistanceTravelled()？
// 因为当前车辆从不同 departPos 出发：
// - car0 departPos=300.0
// - car1 departPos=277.7
// 如果只看 getDistanceTravelled()，刚开始所有车都是 0，会错误认为车间距为 0。
double ApplicationLayerTest::computeOwnRouteProgress() const
{
    if (!traciVehicle || !initialLanePositionKnown) {
        return -1;
    }

    return initialLanePosition + traciVehicle->getDistanceTravelled();
}

// 用有限差分估计本车加速度，用于写入 BSM。
// 公式：
//   acceleration = (currentSpeed - previousSpeed) / deltaT
double ApplicationLayerTest::estimateOwnAcceleration(double currentSpeed)
{
    // 第一次没有历史速度样本，无法计算加速度，返回 0。
    if (lastOwnSpeedSampleAt < SIMTIME_ZERO) {
        lastOwnSpeedSampleAt = simTime();
        lastOwnSpeedForBroadcast = currentSpeed;
        return 0;
    }

    const double deltaT = (simTime() - lastOwnSpeedSampleAt).dbl();
    if (deltaT <= 0) {
        return 0;
    }

    const double acceleration = (currentSpeed - lastOwnSpeedForBroadcast) / deltaT;
    lastOwnSpeedSampleAt = simTime();
    lastOwnSpeedForBroadcast = currentSpeed;
    return acceleration;
}

// 处理 WSA 服务广告。
// 当前实验主路径不依赖 WSA，但 DemoBaseApplLayer 要求应用层保留这个入口。
// 这里沿用 Veins 示例中的兼容逻辑：如果收到服务广告，就切换服务信道并镜像服务。
void ApplicationLayerTest::onWSA(DemoServiceAdvertisment* wsa)
{
    if (currentSubscribedServiceId == -1) {
        mac->changeServiceChannel(static_cast<Channel>(wsa->getTargetChannel()));
        currentSubscribedServiceId = wsa->getPsid();
        if (currentOfferedServiceId != wsa->getPsid()) {
            stopService();
            startService(static_cast<Channel>(wsa->getTargetChannel()), wsa->getPsid(), "Mirrored Traffic Service");
        }
    }
}

// BSM 接收入口。
// 因为 PlatoonSafetyMessage extends DemoSafetyMessage，
// Veins 收到这种消息后会进入 onBSM，而不是 onWSM。
void ApplicationLayerTest::onBSM(DemoSafetyMessage* frame)
{
    // check_and_cast 会检查消息真实类型是否为 PlatoonSafetyMessage。
    // 如果类型不匹配，仿真会直接报错，这比静默失败更容易定位问题。
    auto* bsm = check_and_cast<PlatoonSafetyMessage*>(frame);
    handleStatusMessage(bsm);
}

// 处理 OMNeT++ 自消息。
// 自消息不是网络包，而是定时器事件。
void ApplicationLayerTest::handleSelfMsg(cMessage* msg)
{
    // 周期 BSM 发送定时器。
    if (msg == statusEvt) {
        broadcastPeriodicStatus();
        scheduleAt(simTime() + statusBroadcastInterval, statusEvt);
        return;
    }

    // 周期控制定时器。
    if (msg == caccControlEvt) {
        if (isLeader) {
            applyLeaderControl();
        }
        else if (periodicStatusEnabled) {
            maybeApplyCooperativeControl();
        }
        scheduleAt(simTime() + caccControlInterval, caccControlEvt);
        return;
    }

    // 其他自消息交给父类处理。
    DemoBaseApplLayer::handleSelfMsg(msg);
}

// 每次车辆位置更新时，Veins 会回调这个函数。
// 它是记录速度、间距、加速度等运动学指标的主入口。
void ApplicationLayerTest::handlePositionUpdate(cObject* obj)
{
    // 先让父类刷新 curPosition、curSpeed 等状态。
    DemoBaseApplLayer::handlePositionUpdate(obj);

    // 确保当前模块已经识别到自己对应的车辆 ID。
    initializeRole();

    // 记录本车当前运动指标。
    updateMotionMetrics();
}

// 同步设置车辆颜色。
// 这里同时改两处：
// - SUMO 中车辆颜色
// - OMNeT++ Qtenv 中 node 图标颜色
void ApplicationLayerTest::setVehicleColor(uint8_t red, uint8_t green, uint8_t blue)
{
    if (traciVehicle) {
        traciVehicle->setColor(TraCIColor(red, green, blue, 255));
    }

    if (red > 220 && green < 80) {
        findHost()->getDisplayString().setTagArg("i", 1, "red");
    }
    else if (green > 150 && red < 80) {
        findHost()->getDisplayString().setTagArg("i", 1, "green");
    }
    else if (red > 220 && green > 150) {
        findHost()->getDisplayString().setTagArg("i", 1, "yellow");
    }
    else {
        findHost()->getDisplayString().setTagArg("i", 1, "blue");
    }
}

// 记录运动学结果。
// 这些向量会进入 .vec 文件，plot_results.py 会读取它们画图。
void ApplicationLayerTest::updateMotionMetrics()
{
    if (!roleInitialized || !traciVehicle) {
        return;
    }

    // 当前速度。
    speedVector.record(traciVehicle->getSpeed());

    // 当前记录的是“应用层命令加速度”，不是 SUMO 底层实际加速度。
    // 这样可以直接观察 CACC/头车控制器输出是否平滑。
    accelerationVector.record(lastCommandedAcceleration);

    // 头车没有前车，因此不记录 gap 和 spacing error。
    if (predecessorVehicleId.empty()) {
        return;
    }

    const double gap = computeCurrentGap();
    if (gap >= 0) {
        // 记录净车间距。
        gapVector.record(gap);

        // 记录间距误差：
        // spacingError = 实际 gap - 期望 gap
        // 正数表示间距偏大，负数表示间距偏小。
        spacingErrorVector.record(gap - computeDesiredGap(traciVehicle->getSpeed()));
    }
}
