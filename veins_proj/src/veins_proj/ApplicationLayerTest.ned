package org.car2x.veins.subprojects.veins_proj;

// 引入 Veins 示例应用层基类。
// ApplicationLayerTest 在 C++ 中继承 DemoBaseApplLayer，
// NED 中也要声明 extends DemoBaseApplLayer，才能获得 Veins 应用层接口。
import org.car2x.veins.modules.application.ieee80211p.DemoBaseApplLayer;

// ApplicationLayerTest 是当前项目的应用层模块。
// 每一辆由 TraCIScenarioManager 创建出来的车辆 node，都会挂载一个 appl 子模块。
// applType = "ApplicationLayerTest" 时，OMNeT++ 会实例化这个 NED 模块，
// 并通过 @class 找到对应的 C++ 类 veins_proj::ApplicationLayerTest。
simple ApplicationLayerTest extends DemoBaseApplLayer
{
    parameters:
        // 头车车辆 ID。
        // 当前 SUMO 路由文件中头车叫 car0。
        string leaderVehicleId = default("car0");

        // 车队车辆数量。
        // 当前场景是 car0 ~ car4，共 5 辆。
        int platoonSize = default(5);

        // 是否启用周期 BSM。
        // NoComm 配置设为 false，WithBSM 配置设为 true。
        bool periodicStatusEnabled = default(false);

        // 是否允许 OMNeT++ Qtenv 显示内置消息动画。
        // false 可以减少周期 BSM 造成的界面卡顿和蓝点/红圈干扰。
        bool allowBuiltinAnimations = default(false);

        // BSM 周期广播间隔。
        // 0.01s 表示每秒 100 次状态广播。
        double statusBroadcastInterval @unit(s) = default(0.01s);

        // CACC 控制周期。
        // 头车分段加速度控制和后车 CACC 控制都按这个周期执行。
        double caccControlInterval @unit(s) = default(0.01s);

        // 期望时间头距 h。
        // 期望间距公式：desiredGap = minCooperativeGap + desiredTimeHeadway * currentSpeed。
        double desiredTimeHeadway @unit(s) = default(0.6s);

        // 最小静态净间距 d0。
        double minCooperativeGap @unit(m) = default(2m);

        // 间距误差增益 k_gap。
        // 实际 gap 大于期望 gap 时，该项推动后车加速追近。
        double gapControlGain = default(0.45);

        // 直接前车速度误差增益 k_speed。
        // 前车比本车快时推动加速，前车比本车慢时推动减速。
        double predecessorSpeedGain = default(0.25);

        // 头车加速度噪声标准差。
        // 0 表示完全理想分段加速度曲线，大于 0 表示加入轻微随机扰动。
        double leaderAccelerationNoiseStd = default(0.01);

        // 人工 BSM 丢包概率。
        // 这是应用层人为丢弃，不是无线信道自然丢包。
        double bsmDropProbability = default(0.0);

        // 人工 BSM 额外延迟。
        // 大于 0 时通过 sendDelayedDown 延迟发送。
        double bsmExtraDelay @unit(s) = default(0s);

        // 车辆长度，用于净车间距计算。
        // gap = predecessorRouteProgress - selfRouteProgress - vehicleLength。
        double vehicleLength @unit(m) = default(5m);

    // 绑定到 C++ 实现类。
    @class(veins_proj::ApplicationLayerTest);

    // Qtenv 中应用层模块图标。
    @display("i=block/app2");
}
