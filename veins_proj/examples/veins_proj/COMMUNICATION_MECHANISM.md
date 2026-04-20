# 通信机制说明

## 当前场景用了什么通信
当前项目已经不是早期“只发一条减速 WSM”的版本了，而是两层通信：

1. 周期状态广播  
代码里是自定义的 `ApplicationLayerTestMessage`，`messageType = 0`。  
它承担“简化 BSM”的角色，但实现上仍然走 Veins 的普通 `WSM` 路径。

2. 紧急事件告警  
代码里是同一个消息类型，`messageType = 1`。  
它承担“紧急 WSM”的角色，只在头车发生事件时广播。

消息定义见：
- [ApplicationLayerTestMessage.msg](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/src/veins_proj/ApplicationLayerTestMessage.msg)

## 为什么这样设计
当前实验关心的是“真实无线通信会不会帮助车队更早、更平滑地响应头车事件”。

只做单次事件消息，不足以体现正常巡航阶段的协同信息共享。  
只做周期状态广播，又不足以体现突发事件时的快速告警。

所以当前版本拆成：

- `WithBSM`
  周期广播状态，后车根据“直接前车 + 头车”的信息做协同控制

- `WithBSMAndEmergency`
  在 `WithBSM` 的基础上，头车事件发生时再发紧急告警

## WSM / BSM / WSA 在这个项目里的关系

### WSM
在 Veins 里，只要你的消息继承自 `BaseFrame1609_4`，又不是 `DemoSafetyMessage` 和 `DemoServiceAdvertisment`，它就会走普通 `WSM` 路径，也就是：

- 发送入口：`sendDown(...)`
- 接收入口：`onWSM(BaseFrame1609_4*)`

当前项目的两类自定义消息都走这条路径。

### BSM
Veins 自带的标准安全广播类型是 `DemoSafetyMessage`，对应接收入口：

- `onBSM(DemoSafetyMessage*)`

当前项目没有直接启用 Veins 自带 `DemoSafetyMessage`。  
原因是我们需要在一个统一的自定义消息里同时携带：

- 发送者道路 ID
- 发送者 lanePosition
- 发送者速度、加速度
- 事件目标速度
- 推荐制动时间

所以当前实现采用的是“BSM 风格的自定义周期状态广播”，不是 Veins 内置 BSM 类。

### WSA
`WSA` 用于多信道场景下的服务宣告。  
当前实验没有启用它，因为配置里关闭了 SCH/CCH 切换：

- `*.**.nic.mac1609_4.useServiceChannel = false`
- `*.node[*].appl.dataOnSch = false`

因此：

- 所有消息都直接在 CCH 上发送
- 不切业务信道
- 不需要 `WSA`

## 当前消息发送链路

### 周期状态广播
1. 所有车辆都会在定时器 `statusEvt` 触发时执行 `broadcastPeriodicStatus()`
2. 应用层构造 `ApplicationLayerTestMessage`
3. `messageType` 设为 `0`
4. 填入：
   - 车辆 ID
   - 位置
   - 道路 ID
   - lanePosition
   - 速度
   - 加速度
   - 时间戳
5. 调用 `sendDown(...)`
6. 经过 Veins 的 MAC/PHY/传播过程
7. 接收端进入 `onWSM(...)`
8. `messageType == 0` 时，转到 `handleStatusMessage(...)`
9. 后车更新缓存的前车/头车状态，并尝试执行简化协同控制

### 紧急事件告警
1. 只有头车会在 `handlePositionUpdate(...)` 中调用 `maybeTriggerLeaderEvent()`
2. 当头车到达指定道路和指定位置时，触发一次事件
3. 头车先执行：
   - `traciVehicle->slowDown(eventTargetSpeed, leaderBrakeDuration)`
4. 如果启用了紧急告警：
   - 调用 `broadcastEmergencyWarning()`
5. 应用层构造 `ApplicationLayerTestMessage`
6. `messageType` 设为 `1`
7. 填入：
   - 事件编号
   - 发送位置
   - 目标速度
   - 推荐制动时间
   - 时间戳
8. 调用 `sendDown(...)`
9. 接收端进入 `onWSM(...)`
10. `messageType == 1` 时，转到 `handleEmergencyWarning(...)`
11. 后车记录时延、快速减速、改变颜色、绘制传播线

## 当前消息里有哪些字段

### 周期状态广播关注字段
- `messageType`
- `senderExternalId`
- `senderPos`
- `senderRoadId`
- `senderLanePosition`
- `senderSpeed`
- `senderAcceleration`
- `sendTime`

### 紧急事件告警关注字段
- `messageType`
- `senderExternalId`
- `senderPos`
- `eventId`
- `sendTime`
- `targetSpeed`
- `recommendedBrakeDuration`

## 后车是怎么处理通信消息的

### 收到状态广播后
后车不会简单地“也减速 50%”。  
它会读取：

- 自己和直接前车的车间距
- 直接前车速度
- 头车速度
- 目标时间头距

然后通过简化控制律计算一个新的 `targetSpeed`，再用：

- `traciVehicle->slowDown(targetSpeed, cooperativeBrakeDuration)`

把这个速度目标下发给 SUMO。

这意味着当前方案不是重写 SUMO 跟车模型，而是：

- 继续保留 SUMO 底层运动与安全约束
- 在应用层额外加入通信前馈信息

### 收到紧急告警后
后车会切到更强的响应：

- 记录传播时延
- 调用 `slowDown(targetSpeed, recommendedBrakeDuration)`
- 改成绿色
- 在画布上画消息传播线

## 传播时延和丢包在哪里体现

### 传播时延
实现位置：
- [ChannelAccess.cc](/c:/Users/zyh/Desktop/new/veins_proj/veins/src/veins/base/connectionManager/ChannelAccess.cc)

关键开关：
- [omnetpp.ini](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/omnetpp.ini)
  `*.**.nic.phy80211p.usePropagationDelay = true`

### 接收判决、误码、碰撞
实现位置：
- [Decider80211p.cc](/c:/Users/zyh/Desktop/new/veins_proj/veins/src/veins/modules/phy/Decider80211p.cc)

### MAC 层排队与退避
实现位置：
- [Mac1609_4.cc](/c:/Users/zyh/Desktop/new/veins_proj/veins/src/veins/modules/mac/ieee80211p/Mac1609_4.cc)

## 哪些配置决定通信效果
主要在：

- [omnetpp.ini](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/omnetpp.ini)
- [config.xml](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/config.xml)

关键参数包括：

- `txPower`
- `bitrate`
- `minPowerLevel`
- `noiseFloor`
- `maxInterfDist`
- `usePropagationDelay`
- `SimplePathlossModel.alpha`

## 为什么现在不做多跳
当前车队只有 4 辆车，而且是紧凑编队。  
在这种尺度下，单跳覆盖通常足够。

因此当前实验先做：

- 头车单跳广播给所有后车

这样做的好处是：

- 结果更干净
- 时延分析更直接
- 更容易分清“跟车模型效果”和“通信效果”

如果后面扩展到更长车队，再考虑多跳转发更合适。
