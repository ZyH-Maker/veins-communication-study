//
// PlatoonSafetyMessage
//
// 当前项目的周期状态广播消息。
//
// 它继承 Veins 内置 DemoSafetyMessage，因此天然拥有：
// - senderPos：发送者位置
// - senderSpeed：发送者速度向量
//
// 继承 DemoSafetyMessage 的关键好处：
// - 它会按 BSM 路径进入 ApplicationLayerTest::onBSM(...)
// - 不需要把周期状态广播伪装成 WSM
// - 可以减少旧版本中“周期 WSM 可视化动画太频繁”的干扰
//

import veins.modules.messages.DemoSafetyMessage;

namespace veins_proj;

packet PlatoonSafetyMessage extends veins::DemoSafetyMessage {
    // 发送车辆 ID，例如 "car0"、"car1"。
    string senderExternalId;

    // 发送车辆所在道路 ID。
    string senderRoadId;

    // 发送车辆在当前车道上的纵向位置。
    double senderLanePosition = -1;

    // 发送车辆的路线进度。
    // 当前用于计算后车与直接前车之间的净车间距。
    double senderRouteProgress = -1;

    // 发送车辆估计加速度，单位 m/s^2。
    double senderAcceleration = 0;

    // 发送仿真时刻。
    // 接收端用 simTime() - sendTime 计算 BSM 时延。
    double sendTime = -1;

    // BSM 递增序号。
    // 接收端通过序号缺口估计丢包。
    int sequenceNumber = -1;
}
