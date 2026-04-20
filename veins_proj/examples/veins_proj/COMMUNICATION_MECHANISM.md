# Communication Mechanism

## 1. 当前场景的通信结构

当前项目不是“所有车都参与协同控制”，而是分成两层：

1. 背景随机交通  
   这些车只负责形成真实城市交通干扰，不参与 platoon 通信逻辑。
2. 固定四车 platoon  
   只有 `car0`、`car1`、`car2`、`car3` 会参与：
   - 周期状态广播
   - 紧急事件广播
   - 简化 CACC 控制

这条边界是在应用层里做的，不是通过单独的 node 类型区分。

## 2. 当前用的消息类型

当前项目统一使用：

- [ApplicationLayerTestMessage.msg](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/src/veins_proj/ApplicationLayerTestMessage.msg)

它承载两类消息：

### 周期状态广播

- `messageType = 0`
- 作用相当于“项目自定义的 BSM 风格状态广播”

### 紧急事件广播

- `messageType = 1`
- 作用相当于“项目自定义的紧急 WSM”

## 3. 为什么不用 Veins 内置 BSM

Veins 内置 BSM 更偏向标准示例消息。

当前项目需要统一携带：

- 发送车 ID
- 位置
- 道路 ID
- lanePosition
- 速度
- 加速度
- 发送时间戳
- 事件 ID
- 推荐目标速度
- 推荐制动时长

所以这里使用的是“BSM 风格的自定义消息”，但底层仍然走 Veins 的 802.11p 无线栈。

## 4. 当前消息走哪条协议路径

因为消息继承自：

- `veins::BaseFrame1609_4`

所以发送和接收路径仍然是普通 WSM 路径：

- 发送：`sendDown(...)`
- 接收：`onWSM(BaseFrame1609_4*)`

也就是说：

- 周期状态广播：逻辑上是 BSM 风格
- 实现路径上：仍然走 Veins 的 WSM / 1609.4 / 802.11p

## 5. WSA 在这里为什么没用

当前配置里：

- `*.**.nic.mac1609_4.useServiceChannel = false`
- `*.node[*].appl.dataOnSch = false`

因此：

- 所有消息都直接在 CCH 上发
- 不切到 SCH
- 不需要 WSA 做服务宣告

## 6. 周期状态广播怎么发送

当前只有 platoon 车会周期发状态消息。

发送入口在：

- [ApplicationLayerTest.cc](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/src/veins_proj/ApplicationLayerTest.cc)
  `broadcastPeriodicStatus()`

流程是：

1. `initializeRole()` 判断这辆车是否属于 `car0..car3`
2. 如果是 platoon 成员，并且当前配置启用了 `periodicStatusEnabled`
3. 通过自消息 `statusEvt` 周期触发 `broadcastPeriodicStatus()`
4. 构造 `ApplicationLayerTestMessage`
5. 填入：
   - `senderExternalId`
   - `senderPos`
   - `senderRoadId`
   - `senderLanePosition`
   - `senderSpeed`
   - `senderAcceleration`
   - `sendTime`
6. 调 `sendDown(...)`

## 7. 周期状态广播收到后怎么处理

接收入口在：

- [ApplicationLayerTest.cc](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/src/veins_proj/ApplicationLayerTest.cc)
  `onWSM(...)`
  `handleStatusMessage(...)`

处理流程是：

1. 非 platoon 车辆直接忽略
2. 只有 `car0..car3` 会缓存状态
3. 后车更新：
   - 直接前车最新状态
   - 头车最新状态
4. 如果当前车不是头车，则尝试执行 `maybeApplyCooperativeControl()`

## 8. 简化 CACC 控制怎么做

当前控制律是：

\[
d^* = d_0 + h v
\]

\[
e = gap - d^*
\]

\[
a_{cmd} =
k_{gap} e
+ k_{pred,v}(v_{pred} - v)
+ k_{lead,v}(v_{lead} - v)
+ k_{pred,a} a_{pred}
+ k_{lead,a} a_{lead}
\]

再把控制量离散成目标速度：

\[
v_{target} = v + a_{cmd} \cdot T
\]

然后通过：

- `traciVehicle->slowDown(targetSpeed, cooperativeBrakeDuration)`

把目标速度交给 SUMO。

这意味着当前不是重写 SUMO car-following，而是在 SUMO 之上叠加一个通信前馈控制层。

## 9. 紧急事件广播怎么发送

只有头车 `car0` 会触发紧急事件。

当前是：

- 预热一段时间后
- 按固定周期重复触发事件

发送入口在：

- [ApplicationLayerTest.cc](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/src/veins_proj/ApplicationLayerTest.cc)
  `triggerLeaderEvent()`
  `broadcastEmergencyWarning()`

发送内容包括：

- `eventId`
- `sendTime`
- `targetSpeed`
- `recommendedBrakeDuration`
- `senderPos`

并且同一事件会重复广播多次，提高可靠性。

## 10. 紧急消息收到后怎么处理

入口在：

- [ApplicationLayerTest.cc](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/src/veins_proj/ApplicationLayerTest.cc)
  `handleEmergencyWarning(...)`

处理流程：

1. 只有 platoon 后车会处理
2. 非头车、并且发送者必须是头车
3. 按 `eventId` 去重，避免重复处理同一事件
4. 记录紧急消息时延
5. 调用：
   - `slowDown(targetSpeed, recommendedBrakeDuration)`
6. 修改颜色并画传播线

## 11. 时延和丢包在哪里体现

当前仍然走 Veins 原生无线通信栈，所以：

### 传播时延

实现位置：

- [ChannelAccess.cc](/c:/Users/zyh/Desktop/new/veins_proj/veins/src/veins/base/connectionManager/ChannelAccess.cc)

配置开关：

- [omnetpp.ini](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/omnetpp.ini)
  `*.**.nic.phy80211p.usePropagationDelay = true`

### 丢包 / 接收失败

由这些共同决定：

- 发射功率
- 最小接收门限
- 噪声底
- 路径损耗
- 建筑物阴影
- MAC 竞争

主要代码位置：

- [Decider80211p.cc](/c:/Users/zyh/Desktop/new/veins_proj/veins/src/veins/modules/phy/Decider80211p.cc)
- [Mac1609_4.cc](/c:/Users/zyh/Desktop/new/veins_proj/veins/src/veins/modules/mac/ieee80211p/Mac1609_4.cc)

## 12. 建筑物遮挡现在是否生效

是生效的。

当前 `config.xml` 已经启用了：

- `SimplePathlossModel`
- `SimpleObstacleShadowing`

并且障碍物来自：

- [erlangen.poly.xml](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/erlangen.poly.xml)

所以这版场景已经不是“空旷跑道广播”，而是：

- 城市道路
- 建筑物遮挡
- 随机背景交通中的 platoon 通信
