# 通信机制说明

## 当前版本使用的通信

当前项目只保留一种车联网通信：周期 BSM 状态广播。

消息类型是 [`PlatoonSafetyMessage.msg`](../../src/veins_proj/PlatoonSafetyMessage.msg)。它继承 Veins 内置 `DemoSafetyMessage`，因此接收端进入 `ApplicationLayerTest::onBSM(...)`，不再走旧版本的 `onWSM(...)` 紧急消息路径。

当前版本已经删除旧逻辑中的周期 WSM 和紧急 WSM 控制链路。实验重点变成：在相同头车扰动下，对比无通信跟车和 BSM-CACC 跟车。

## 两种实验配置

`NoComm`

- 不发送周期 BSM。
- 头车仍由应用层分段加速度曲线控制。
- 后车不执行 CACC，主要受 SUMO 原始跟车模型影响。

`WithBSM`

- 所有车周期发送 BSM。
- 后车根据直接前车的最新 BSM 计算 CACC 命令加速度。
- 后车通过 TraCI `setSpeed(...)` 下发目标速度。
- follower 会设置 `speedMode = 0`，让 CACC 控制更直接作用到车辆上。

## BSM 中包含什么

`PlatoonSafetyMessage` 继承自 `DemoSafetyMessage`，自带：

- `senderPos`：发送者位置。
- `senderSpeed`：发送者速度向量。

当前项目额外加入：

- `senderExternalId`：发送车辆 ID，例如 `car0`。
- `senderRoadId`：发送车辆所在道路 ID。
- `senderLanePosition`：发送车辆在车道上的位置。
- `senderRouteProgress`：发送车辆路线进度，用于计算净车间距。
- `senderAcceleration`：发送车辆估计加速度。
- `sendTime`：发送仿真时刻，用于计算 BSM 时延。
- `sequenceNumber`：递增序号，用于估计丢包。

## 接收 BSM 后做什么

接收端不会“收到 BSM 就立刻减速”。当前处理分两步：

1. `onBSM(...)` 把消息转换成 `PlatoonSafetyMessage`。
2. `handleStatusMessage(...)` 更新 `latestStates`，记录时延和丢包。

CACC 控制由 `caccControlEvt` 周期触发。这样做的好处是控制频率稳定，不会因为某一帧 BSM 到达时间抖动而让控制器忽快忽慢。

## 当前 CACC 公式

当前后车只使用直接前车的 BSM：

```text
desiredGap = minCooperativeGap + desiredTimeHeadway * currentSpeed
gapError = currentGap - desiredGap
relativeSpeed = predecessorSpeed - currentSpeed

a_cmd =
    (gapControlGain * gapError + predecessorSpeedGain * relativeSpeed)
    / (predecessorSpeedGain * desiredTimeHeadway + caccControlInterval)
```

含义：

- `gapError > 0`：实际间距太大，后车倾向加速。
- `gapError < 0`：实际间距太小，后车倾向减速。
- `relativeSpeed > 0`：前车比本车快，后车倾向加速。
- `relativeSpeed < 0`：前车比本车慢，后车倾向减速。

当前版本不使用头车权重项，只用直接前车信息。这一点要和之前讨论过的“头车权重更大”的版本区分开。

## BSM 时延和丢包统计

BSM 时延：

```text
latency = receiveTime - sendTime
```

丢包估计：

```text
missingCount = currentSequenceNumber - lastSequenceNumber - 1
```

注意：丢包时刻记录的是“接收端发现序号缺口的时刻”，不是丢失包真实发送的时刻。

## 为什么 BSM 不画成频繁红圈

当前周期消息使用 BSM 路径，不再把状态广播当作 WSM 发送。并且 `allowBuiltinAnimations = false` 时会关闭 OMNeT++ 内置消息动画。这样可以减少每 0.01 秒发包导致的界面视觉干扰。
