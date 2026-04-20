#include "veins_proj/ApplicationLayerTest.h"

#include <algorithm>

using namespace veins;
using namespace veins_proj;

namespace veins_proj {

std::map<std::string, double> ApplicationLayerTest::distanceByVehicle;

} // namespace veins_proj

Define_Module(veins_proj::ApplicationLayerTest);

namespace {

constexpr int MSG_TYPE_STATUS = 0;
constexpr int MSG_TYPE_EMERGENCY = 1;

} // namespace

void ApplicationLayerTest::initialize(int stage)
{
    DemoBaseApplLayer::initialize(stage);

    if (stage == 0) {
        distanceByVehicle.clear();

        leaderVehicleId = par("leaderVehicleId").stdstringValue();
        platoonSize = par("platoonSize");

        periodicStatusEnabled = par("periodicStatusEnabled").boolValue();
        emergencyWarningEnabled = par("emergencyWarningEnabled").boolValue();
        allowBuiltinAnimations = par("allowBuiltinAnimations").boolValue();
        cooperativeControlOverridesCarFollowing = par("cooperativeControlOverridesCarFollowing").boolValue();
        cooperativeSpeedMode = par("cooperativeSpeedMode");

        if (!allowBuiltinAnimations) {
            cModule* systemModule = getSimulation()->getSystemModule();
            if (systemModule) {
                systemModule->setBuiltinAnimationsAllowed(false);
            }
        }

        statusBroadcastInterval = par("statusBroadcastInterval");

        desiredTimeHeadway = par("desiredTimeHeadway").doubleValue();
        minCooperativeGap = par("minCooperativeGap").doubleValue();
        gapControlGain = par("gapControlGain").doubleValue();
        predecessorSpeedGain = par("predecessorSpeedGain").doubleValue();
        leaderSpeedGain = par("leaderSpeedGain").doubleValue();
        predecessorAccelerationGain = par("predecessorAccelerationGain").doubleValue();
        leaderAccelerationGain = par("leaderAccelerationGain").doubleValue();
        cooperativeBrakeDuration = par("cooperativeBrakeDuration");
        maxCooperativeAcceleration = par("maxCooperativeAcceleration").doubleValue();
        maxCooperativeDeceleration = par("maxCooperativeDeceleration").doubleValue();

        eventRoadId = par("eventRoadId").stdstringValue();
        eventTriggerPos = par("eventTriggerPos").doubleValue();
        eventCooldown = par("eventCooldown");
        eventWarmupTime = par("eventWarmupTime");
        eventRepeatInterval = par("eventRepeatInterval");
        eventRepeatCount = par("eventRepeatCount");
        eventTargetSpeed = par("eventTargetSpeed").doubleValue();
        leaderBrakeDuration = par("leaderBrakeDuration");
        emergencyBrakeDuration = par("emergencyBrakeDuration");
        emergencyBroadcastRepeatCount = par("emergencyBroadcastRepeatCount");
        emergencyBroadcastRepeatInterval = par("emergencyBroadcastRepeatInterval");

        vehicleLength = par("vehicleLength").doubleValue();

        visualizationGroup = annotations ? annotations->createGroup("platoonEmergencyWarnings") : nullptr;
        statusEvt = new cMessage("periodicStatus");
        leaderEventEvt = new cMessage("leaderEvent");
    }
}

void ApplicationLayerTest::finish()
{
    recordScalar("statusMessagesSent", statusMessagesSent);
    recordScalar("statusMessagesReceived", statusMessagesReceived);
    recordScalar("emergencyWarningsSent", emergencyWarningsSent);
    recordScalar("emergencyWarningsReceived", emergencyWarningsReceived);
    recordScalar("triggeredEventCount", triggeredEventCount);

    if (emergencyWarningsReceived > 0) {
        recordScalar("meanEmergencyLatency", latencySum / emergencyWarningsReceived);
    }

    cancelAndDelete(statusEvt);
    statusEvt = nullptr;

    cancelAndDelete(leaderEventEvt);
    leaderEventEvt = nullptr;

    DemoBaseApplLayer::finish();
}

void ApplicationLayerTest::initializeRole()
{
    if (roleInitialized || !mobility) return;

    vehicleId = mobility->getExternalId();
    const int vehicleIndex = extractVehicleIndex(vehicleId);
    isPlatoonMember = (vehicleIndex >= 0 && vehicleIndex < platoonSize);
    isLeader = isPlatoonMember && (vehicleId == leaderVehicleId);
    predecessorVehicleId = makePredecessorVehicleId();
    roleInitialized = true;

    if (!isPlatoonMember) {
        return;
    }

    if (!vectorNamesInitialized) {
        speedVector.setName(("speed_" + vehicleId).c_str());
        gapVector.setName(("gap_" + vehicleId).c_str());
        accelerationVector.setName(("acceleration_" + vehicleId).c_str());
        latencyVector.setName(("emergencyLatency_" + vehicleId).c_str());
        vectorNamesInitialized = true;
    }

    if (periodicStatusEnabled && statusEvt && !statusEvt->isScheduled()) {
        scheduleAt(simTime() + uniform(0, statusBroadcastInterval.dbl()), statusEvt);
    }

    // 为了保证实验能获得足够样本，头车事件改成“预热后定时重复触发”。
    // 当前默认：
    // - 40s 后第一次触发
    // - 之后每 80s 触发一次
    // - 一共 3 次
    //
    // 这样就不会再出现“事件只在 237s 发生一次”的问题。
    if (isLeader && leaderEventEvt && !leaderEventEvt->isScheduled() && eventRepeatCount > 0) {
        scheduleAt(simTime() + eventWarmupTime, leaderEventEvt);
    }

    setVehicleColor(80, 80, 255);
}

std::string ApplicationLayerTest::makePredecessorVehicleId() const
{
    if (!isPlatoonMember) return "";
    const int vehicleIndex = extractVehicleIndex(vehicleId);
    if (vehicleIndex <= 0) return "";
    return "car" + std::to_string(vehicleIndex - 1);
}

int ApplicationLayerTest::extractVehicleIndex(const std::string& id) const
{
    if (id.rfind("car", 0) != 0) return -1;
    try {
        return std::stoi(id.substr(3));
    }
    catch (...) {
        return -1;
    }
}

void ApplicationLayerTest::broadcastPeriodicStatus()
{
    if (!traciVehicle || !roleInitialized || !isPlatoonMember) return;

    auto* wsm = new ApplicationLayerTestMessage();
    populateWSM(wsm);

    wsm->setMessageType(MSG_TYPE_STATUS);
    wsm->setSenderExternalId(vehicleId.c_str());
    wsm->setSenderPos(curPosition);
    wsm->setSenderRoadId(traciVehicle->getRoadId().c_str());
    wsm->setSenderLanePosition(traciVehicle->getLanePosition());
    wsm->setSenderSpeed(traciVehicle->getSpeed());
    wsm->setSenderAcceleration(estimateOwnAcceleration(traciVehicle->getSpeed()));
    wsm->setSenderAddress(myId);
    wsm->setSendTime(simTime().dbl());
    wsm->setTargetSpeed(traciVehicle->getSpeed());

    statusMessagesSent++;
    sendDown(wsm);
}

void ApplicationLayerTest::maybeTriggerLeaderEvent()
{
    // 旧的空间位置触发入口保留，但当前实验已经改成更稳的定时触发。
    // 这样做是为了避免：
    // 1. 事件只在仿真尾部命中一次
    // 2. 位置窗口太窄导致样本量不足
}

void ApplicationLayerTest::triggerLeaderEvent()
{
    if (!isLeader || !traciVehicle) return;
    if (triggeredEventCount >= eventRepeatCount) return;
    if (simTime() - lastEmergencyEventAt < eventCooldown) return;

    lastEmergencyEventAt = simTime();
    triggeredEventCount++;

    // 头车自身执行一次明显减速，作为全队扰动源。
    traciVehicle->slowDown(eventTargetSpeed, leaderBrakeDuration);
    setVehicleColor(255, 0, 0);

    if (emergencyWarningEnabled) {
        broadcastEmergencyWarning();
    }

    if (leaderEventEvt && triggeredEventCount < eventRepeatCount) {
        scheduleAt(simTime() + eventRepeatInterval, leaderEventEvt);
    }
}

void ApplicationLayerTest::broadcastEmergencyWarning()
{
    if (!traciVehicle) return;

    const int eventId = nextEventId++;
    emergencyWarningsSent++;

    // 为提高可靠性，对同一事件重复广播多次。
    // 接收端会按 eventId 去重，所以不会把同一事件重复处理。
    for (int i = 0; i < emergencyBroadcastRepeatCount; ++i) {
        auto* wsm = new ApplicationLayerTestMessage();
        populateWSM(wsm);

        wsm->setMessageType(MSG_TYPE_EMERGENCY);
        wsm->setSenderExternalId(vehicleId.c_str());
        wsm->setSenderPos(curPosition);
        wsm->setSenderRoadId(traciVehicle->getRoadId().c_str());
        wsm->setSenderLanePosition(traciVehicle->getLanePosition());
        wsm->setSenderSpeed(traciVehicle->getSpeed());
        wsm->setSenderAcceleration(estimateOwnAcceleration(traciVehicle->getSpeed()));
        wsm->setSenderAddress(myId);
        wsm->setSendTime(simTime().dbl());
        wsm->setEventId(eventId);
        wsm->setTargetSpeed(eventTargetSpeed);
        wsm->setRecommendedBrakeDuration(emergencyBrakeDuration.dbl());

        // 这里不做 sendDelayedDown，而是直接送给 MAC。
        // 多个重复包会由底层排队发送，接收端通过同 eventId 去重。
        sendDown(wsm);
    }

    visualizeEmergencyBroadcast(eventId);
}

void ApplicationLayerTest::handleStatusMessage(const ApplicationLayerTestMessage* wsm)
{
    if (!isPlatoonMember) return;
    const int senderIndex = extractVehicleIndex(wsm->getSenderExternalId());
    if (senderIndex < 0 || senderIndex >= platoonSize) return;
    if (wsm->getSenderExternalId() == vehicleId) return;

    VehicleState& state = latestStates[wsm->getSenderExternalId()];
    state.valid = true;
    state.position = wsm->getSenderPos();
    state.roadId = wsm->getSenderRoadId();
    state.lanePosition = wsm->getSenderLanePosition();
    state.speed = wsm->getSenderSpeed();
    state.acceleration = wsm->getSenderAcceleration();
    state.timestamp = simTime();

    statusMessagesReceived++;

    if (isPlatoonMember && !isLeader) {
        maybeApplyCooperativeControl();
    }
}

void ApplicationLayerTest::handleEmergencyWarning(const ApplicationLayerTestMessage* wsm)
{
    if (!isPlatoonMember) return;
    if (isLeader) return;
    if (wsm->getSenderExternalId() != leaderVehicleId) return;
    if (wsm->getEventId() <= lastHandledEmergencyEventId) return;

    lastHandledEmergencyEventId = wsm->getEventId();
    emergencyWarningsReceived++;

    const double latency = simTime().dbl() - wsm->getSendTime();
    latencySum += latency;
    latencyVector.record(latency);

    if (traciVehicle) {
        traciVehicle->slowDown(wsm->getTargetSpeed(), SimTime(wsm->getRecommendedBrakeDuration(), SIMTIME_S));
    }

    setVehicleColor(0, 200, 0);
    visualizeEmergencyReception(wsm);
}

void ApplicationLayerTest::maybeApplyCooperativeControl()
{
    if (!isPlatoonMember) return;
    if (!traciVehicle || predecessorVehicleId.empty()) return;

    auto predecessorIt = latestStates.find(predecessorVehicleId);
    auto leaderIt = latestStates.find(leaderVehicleId);

    if (predecessorIt == latestStates.end() || !predecessorIt->second.valid) return;
    if (leaderIt == latestStates.end() || !leaderIt->second.valid) return;

    const double currentSpeed = traciVehicle->getSpeed();
    const double currentGap = computeCurrentGap();
    if (currentGap < 0) return;

    double commandedAcceleration = computeCaccCommandAcceleration(
        currentGap,
        currentSpeed,
        predecessorIt->second,
        leaderIt->second);

    commandedAcceleration = clampCommandedAcceleration(commandedAcceleration);

    double targetSpeed = currentSpeed + commandedAcceleration * cooperativeBrakeDuration.dbl();
    const double maxSpeed = traciVehicle->getMaxSpeed();
    targetSpeed = std::max(0.0, std::min(targetSpeed, maxSpeed));

    // 这里保持为 slowDown(targetSpeed, T)。
    // 也就是说，应用层只给 SUMO 一个“在 T 时间内调整到目标速度”的建议，
    // 具体轨迹仍然由 SUMO 车辆模型与安全约束共同决定。
    traciVehicle->slowDown(targetSpeed, cooperativeBrakeDuration);
}

double ApplicationLayerTest::computeDesiredGap(double currentSpeed) const
{
    return minCooperativeGap + desiredTimeHeadway * std::max(0.0, currentSpeed);
}

double ApplicationLayerTest::computeCaccCommandAcceleration(
    double currentGap,
    double currentSpeed,
    const VehicleState& predecessorState,
    const VehicleState& leaderState) const
{
    const double desiredGap = computeDesiredGap(currentSpeed);
    const double gapError = currentGap - desiredGap;

    const double predecessorSpeedError = predecessorState.speed - currentSpeed;
    const double leaderSpeedError = leaderState.speed - currentSpeed;

    const double predecessorAccelerationFeedforward = predecessorState.acceleration;
    const double leaderAccelerationFeedforward = leaderState.acceleration;

    return gapControlGain * gapError
        + predecessorSpeedGain * predecessorSpeedError
        + leaderSpeedGain * leaderSpeedError
        + predecessorAccelerationGain * predecessorAccelerationFeedforward
        + leaderAccelerationGain * leaderAccelerationFeedforward;
}

double ApplicationLayerTest::clampCommandedAcceleration(double commandedAcceleration) const
{
    return std::max(-maxCooperativeDeceleration,
        std::min(commandedAcceleration, maxCooperativeAcceleration));
}

double ApplicationLayerTest::computeCurrentGap() const
{
    if (!traciVehicle || predecessorVehicleId.empty()) return -1;

    auto predecessorIt = distanceByVehicle.find(predecessorVehicleId);
    auto selfIt = distanceByVehicle.find(vehicleId);
    if (predecessorIt == distanceByVehicle.end() || selfIt == distanceByVehicle.end()) return -1;

    return predecessorIt->second - selfIt->second - vehicleLength;
}

double ApplicationLayerTest::estimateOwnAcceleration(double currentSpeed)
{
    if (lastOwnSpeedSampleAt < SIMTIME_ZERO) {
        lastOwnSpeedSampleAt = simTime();
        lastOwnSpeedForBroadcast = currentSpeed;
        return 0;
    }

    const double deltaT = (simTime() - lastOwnSpeedSampleAt).dbl();
    if (deltaT <= 0) return 0;

    const double acceleration = (currentSpeed - lastOwnSpeedForBroadcast) / deltaT;
    lastOwnSpeedSampleAt = simTime();
    lastOwnSpeedForBroadcast = currentSpeed;
    return acceleration;
}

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

void ApplicationLayerTest::onWSM(BaseFrame1609_4* frame)
{
    auto* wsm = check_and_cast<ApplicationLayerTestMessage*>(frame);

    if (wsm->getMessageType() == MSG_TYPE_STATUS) {
        handleStatusMessage(wsm);
        return;
    }

    if (wsm->getMessageType() == MSG_TYPE_EMERGENCY) {
        handleEmergencyWarning(wsm);
        return;
    }
}

void ApplicationLayerTest::handleSelfMsg(cMessage* msg)
{
    if (msg == statusEvt) {
        broadcastPeriodicStatus();
        scheduleAt(simTime() + statusBroadcastInterval, statusEvt);
        return;
    }

    if (msg == leaderEventEvt) {
        triggerLeaderEvent();
        return;
    }

    DemoBaseApplLayer::handleSelfMsg(msg);
}

void ApplicationLayerTest::handlePositionUpdate(cObject* obj)
{
    DemoBaseApplLayer::handlePositionUpdate(obj);
    initializeRole();
    updateMotionMetrics();
}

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

void ApplicationLayerTest::visualizeEmergencyBroadcast(int eventId)
{
    if (!annotations) return;
    annotations->drawBubble(curPosition, "Emergency WSM " + std::to_string(eventId));
}

void ApplicationLayerTest::visualizeEmergencyReception(const ApplicationLayerTestMessage* wsm)
{
    if (!annotations) return;

    auto* line = annotations->drawLine(wsm->getSenderPos(), curPosition, "green", visualizationGroup);
    annotations->scheduleErase(0.8, line);
    annotations->drawBubble(curPosition, vehicleId + " recv emergency");
}

void ApplicationLayerTest::updateMotionMetrics()
{
    if (!roleInitialized || !traciVehicle || !isPlatoonMember) return;

    const double travelledDistance = traciVehicle->getDistanceTravelled();
    distanceByVehicle[vehicleId] = travelledDistance;

    speedVector.record(traciVehicle->getSpeed());
    accelerationVector.record(traciVehicle->getAcceleration());

    if (predecessorVehicleId.empty()) return;

    const double gap = computeCurrentGap();
    if (gap >= 0) {
        gapVector.record(gap);
    }
}
