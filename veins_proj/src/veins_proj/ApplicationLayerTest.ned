//
// 这个 NED 文件声明当前实验使用的应用层模块。
//
// 当前模块支持三种模式：
// 1. NoComm：无通信，只依赖 SUMO 默认跟车模型
// 2. WithBSM：周期状态广播 + 简化 CACC 协同控制
// 3. WithBSMAndEmergency：周期状态广播 + 紧急事件告警
//

package org.car2x.veins.subprojects.veins_proj;

import org.car2x.veins.modules.application.ieee80211p.DemoBaseApplLayer;

simple ApplicationLayerTest extends DemoBaseApplLayer
{
    parameters:
        // 头车在 SUMO 中的车辆 ID。
        string leaderVehicleId = default("car0");

        // 车队总车数。
        int platoonSize = default(4);

        // 是否启用周期状态广播。
        // 这类消息在项目里承担“BSM 风格状态共享”的作用。
        bool periodicStatusEnabled = default(false);

        // 是否启用紧急事件告警广播。
        // 这类消息承担“紧急 WSM”的作用。
        bool emergencyWarningEnabled = default(false);

        // 是否允许 Qtenv 继续显示 OMNeT++ 自带的消息飞行动画。
        //
        // 这里说的“内置动画”是指 send()/sendDirect() 时，Qtenv 默认画出的蓝色飞点。
        // 当前项目里周期状态广播频率很高，如果保留这类默认动画，界面会被大量蓝点淹没。
        //
        // true  : 保留 Qtenv 默认蓝点动画
        // false : 关闭默认蓝点动画，只保留我们自己写的紧急消息传播线/气泡可视化
        bool allowBuiltinAnimations = default(false);

        // 在通信模式下，是否让应用层控制更强地覆盖 SUMO 默认跟车结果。
        // true  : follower 使用更强的 TraCI 速度控制，弱化 SUMO 原始跟车主导权
        // false : 仍然主要依赖 SUMO 跟车模型，应用层只做温和修正
        bool cooperativeControlOverridesCarFollowing = default(true);

        // TraCI setSpeedMode 的 bitset。
        // 30 表示关闭“安全速度”检查，但保留加减速度等其余限制。
        // 这样 follower 会更听应用层指令，不会被 SUMO 默认 car-following 完全压住。
        int cooperativeSpeedMode = default(30);

        // 周期状态广播的发送周期。
        double statusBroadcastInterval @unit(s) = default(0.1s);

        // 协同控制使用的目标时间头距 h。
        double desiredTimeHeadway @unit(s) = default(0.8s);

        // 协同控制中的最小静态安全间距 d0。
        double minCooperativeGap @unit(m) = default(4m);

        // CACC 控制律中的车间距误差增益 k_gap。
        double gapControlGain = default(0.18);

        // CACC 控制律中的直接前车速度误差增益 k_pred_v。
        double predecessorSpeedGain = default(0.30);

        // CACC 控制律中的头车速度误差增益 k_lead_v。
        double leaderSpeedGain = default(0.55);

        // CACC 控制律中的直接前车加速度前馈增益 k_pred_a。
        double predecessorAccelerationGain = default(0.05);

        // CACC 控制律中的头车加速度前馈增益 k_lead_a。
        double leaderAccelerationGain = default(0.25);

        // 每次下发目标速度时，给 SUMO 的平滑执行时间窗 T。
        double cooperativeBrakeDuration @unit(s) = default(0.3s);

        // 将 CACC 算出的目标加速度限制在一个合理范围内，防止控制过冲。
        double maxCooperativeAcceleration = default(2.5);
        double maxCooperativeDeceleration = default(4.5);

        // 头车事件触发所在道路 ID。
        string eventRoadId = default("top");

        // 头车在 eventRoadId 上到达该位置附近时触发事件。
        double eventTriggerPos @unit(m) = default(800m);

        // 为避免重复触发，设置事件冷却时间。
        double eventCooldown @unit(s) = default(5s);

        // 首次事件触发前的预热时间。
        // 这样车辆先进入稳定巡航，再开始做事件实验。
        double eventWarmupTime @unit(s) = default(40s);

        // 重复事件之间的时间间隔。
        // 当前默认 80s，因此 240s 仿真里通常会得到 3 次事件样本。
        double eventRepeatInterval @unit(s) = default(80s);

        // 单次仿真里最多触发多少次事件。
        int eventRepeatCount = default(3);

        // 头车事件目标速度，单位 m/s。
        double eventTargetSpeed = default(10);

        // 头车从当前速度减到事件目标速度所需时间。
        double leaderBrakeDuration @unit(s) = default(1.2s);

        // 后车收到紧急告警后执行快速制动所需时间。
        double emergencyBrakeDuration @unit(s) = default(0.6s);

        // 为提高紧急告警可靠性，头车对同一事件重复广播若干次。
        int emergencyBroadcastRepeatCount = default(3);
        double emergencyBroadcastRepeatInterval @unit(s) = default(0.05s);

        // 用于计算净车间距的车辆长度。
        double vehicleLength @unit(m) = default(5m);

    @class(veins_proj::ApplicationLayerTest);
    @display("i=block/app2");
}
