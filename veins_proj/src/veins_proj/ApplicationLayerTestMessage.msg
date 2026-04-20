//
// 该消息统一承载两类应用层广播：
// 1. 周期状态广播：相当于本项目中的简化 BSM
// 2. 事件告警广播：相当于紧急 WSM
//

import veins.modules.messages.BaseFrame1609_4;
import veins.base.utils.SimpleAddress;
import veins.base.utils.Coord;

namespace veins_proj;

packet ApplicationLayerTestMessage extends veins::BaseFrame1609_4 {
    // 消息类型：0 表示周期状态广播，1 表示事件告警广播。
    int messageType = 0;

    // 发送车辆的 SUMO 外部 ID，例如 car0。
    string senderExternalId;

    // 发送时车辆的位置。
    veins::Coord senderPos;

    // 发送时车辆所在道路 ID，例如 top、bottom。
    string senderRoadId;

    // 发送时车辆在当前道路上的纵向位置。
    double senderLanePosition = -1;

    // 发送时车辆速度。
    double senderSpeed = -1;

    // 发送时车辆加速度。
    double senderAcceleration = 0;

    // 发送车辆的链路层地址。
    veins::LAddress::L2Type senderAddress = -1;

    // 发送时间戳。
    double sendTime = -1;

    // 事件编号。对于状态广播可保持为 -1。
    int eventId = -1;

    // 事件建议目标速度。状态广播时可直接写当前速度。
    double targetSpeed = -1;

    // 事件建议制动时长。状态广播时保持为 0。
    double recommendedBrakeDuration = 0;
}
