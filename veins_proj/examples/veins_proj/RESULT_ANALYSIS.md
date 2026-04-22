# 结果分析说明

## 当前应该看哪些结果

当前实验只比较两种配置：

- `NoComm`：无周期 BSM，后车不执行 BSM-CACC。
- `WithBSM`：周期 BSM，后车执行直接前车 CACC。

重点不是看“有没有紧急 WSM”，因为当前版本已经不使用 WSM 紧急消息。重点是看 BSM-CACC 是否让车队在头车扰动下保持更稳定的速度、加速度和净车间距。

## 图像输出

运行：

```bash
python plot_results.py
```

默认输出到：

```text
analysis/plots
```

每个配置会生成一组图：

- `cacc_speed.png`：该配置下所有车辆速度画在一张图里。
- `cacc_acceleration.png`：该配置下所有车辆命令加速度画在一张图里。
- `cacc_spacing.png`：该配置下所有后车净车间距画在一张图里。
- `cacc_spacing_error.png`：该配置下所有后车间距误差画在一张图里。
- `speed_car0.png` ~ `speed_car4.png`：每辆车单独速度图。
- `acceleration_car0.png` ~ `acceleration_car4.png`：每辆车单独命令加速度图。
- `gap_car1.png` ~ `gap_car4.png`：每辆后车单独净车间距图。

每张图中的红色虚线表示头车加速度曲线发生切换的时刻。

## BSM 通信报告

脚本还会生成：

```text
analysis/plots/bsm_communication_report.txt
```

其中包含：

- 每辆车生成的 BSM 数量。
- 每辆车收到的 BSM 数量。
- 丢包率，格式为 `lost/expected (percentage)`。
- 丢包检测时刻。
- 平均 BSM 时延。

注意：`NoComm` 不发送 BSM，所以报告中会说明该配置没有 BSM。

## 怎么判断 WithBSM 是否有效

优先看这几个现象：

1. 速度跟随是否更一致

如果 `WithBSM` 中后车速度更快响应头车变化，并且没有明显过冲，说明通信控制有正作用。

2. 加速度是否更平滑

如果 `WithBSM` 的后车命令加速度频繁尖峰，说明 CACC 参数可能过激。

3. 净车间距是否更稳定

如果 `WithBSM` 的 `gap_car1` ~ `gap_car4` 更接近期望间距，并且扰动后恢复更快，说明 CACC 有效果。

4. 间距误差是否更小

`spacingError = actualGap - desiredGap`。

- 正数：实际间距比期望大，车队拉开。
- 负数：实际间距比期望小，车队过近。
- 接近 0：更接近期望跟车状态。

## 如果 NoComm 和 WithBSM 很像，说明什么

如果两组曲线几乎重合，通常有三种可能：

- 当前扰动不够强，SUMO 原始跟车模型已经能很好跟随。
- CACC 参数过保守，对速度下发影响不明显。
- BSM 延迟和丢包都接近 0，通信优势没有通过更复杂场景体现出来。

这不一定说明“通信永远没用”，只能说明在当前场景、参数和控制权设置下，通信带来的差异不明显。

## 当前加速度图的含义

当前 `acceleration_*` 记录的是应用层命令加速度 `lastCommandedAcceleration`，不是 SUMO 内部真实加速度。

这样做的原因是：本实验主要想看控制器输出是否平滑。若要分析 SUMO 真实执行加速度，需要额外记录 `traciVehicle->getAcceleration()` 并在图中区分“命令加速度”和“实际加速度”。

## 推荐分析顺序

1. 先看 `NoComm/cacc_speed.png` 和 `WithBSM/cacc_speed.png`。
2. 再看 `NoComm/cacc_spacing.png` 和 `WithBSM/cacc_spacing.png`。
3. 然后看单车图，例如 `gap_car4.png`，判断扰动是否沿队列放大。
4. 最后看 `bsm_communication_report.txt`，确认 BSM 时延和丢包是否正常。
