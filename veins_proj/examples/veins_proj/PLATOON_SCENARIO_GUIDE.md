# 车队场景运行说明

## 当前场景

当前场景是一个长直道上的 5 车队列实验，用于观察 BSM-CACC 在头车连续扰动下的跟随效果。

车队车辆：

- `car0`：头车。
- `car1` ~ `car4`：后车。

路由文件是 [`platoon_loop.rou.xml`](platoon_loop.rou.xml)。车辆初始速度为 `25.5 m/s`，车辆长度为 `5 m`，初始车间距由 `departPos` 决定。

当前不是 Erlangen 随机交通场景，也不是旧版本的 3 车急刹车场景。

## 头车运动

头车由 `ApplicationLayerTest::applyLeaderControl()` 控制。控制输入来自 `leaderBaseAcceleration(...)` 的分段加速度曲线：

- `0s - 10s`：预热，0 加速度。
- `10s - 42s`：弱加速。
- `52s - 84s`：弱减速。
- `94s - 110s`：中等加速。
- `125s - 141s`：中等减速。
- `151s - 159s`：较强加速。
- `179s - 187s`：较强减速。
- `197s - 201s`：强加速。
- `221s - 225s`：强减速。

这些变速时刻会在绘图脚本中用红色虚线标出来。

## 两种运行配置

`NoComm`

```bash
opp_run -u Cmdenv -c NoComm -f omnetpp.ini
```

含义：

- 不启用周期 BSM。
- 头车仍按分段加速度曲线运动。
- 后车不执行 BSM-CACC。

`WithBSM`

```bash
opp_run -u Cmdenv -c WithBSM -f omnetpp.ini
```

含义：

- 所有车辆周期发送 BSM。
- 后车使用直接前车 BSM 执行 CACC。
- 记录 BSM 时延和丢包。

如果在 Instant Veins/OMNeT++ IDE 中运行，可以在 Run Configurations 里分别选择 `NoComm` 和 `WithBSM`。

## 主要配置文件

- [`omnetpp.ini`](omnetpp.ini)：OMNeT++、Veins、无线通信和 CACC 参数。
- [`platoon_loop.sumo.cfg`](platoon_loop.sumo.cfg)：SUMO 场景入口配置。
- [`platoon_loop.rou.xml`](platoon_loop.rou.xml)：车辆类型、路线和初始位置。
- [`ApplicationLayerTest.cc`](../../src/veins_proj/ApplicationLayerTest.cc)：BSM 发送、BSM 接收、头车控制、后车 CACC 控制。
- [`PlatoonSafetyMessage.msg`](../../src/veins_proj/PlatoonSafetyMessage.msg)：自定义 BSM 字段。

## 导出和画图

先运行仿真，得到 `results/*.sca` 和 `results/*.vec`。

然后导出 CSV：

```bash
python export_results.py
```

再画图：

```bash
python plot_results.py
```

默认输出目录：

- CSV：`analysis/export`
- 图片和报告：`analysis/plots`

## 调参重点

优先调这些参数：

- `desiredTimeHeadway`：期望时间头距，越大则期望间距越大。
- `minCooperativeGap`：最低静态净间距。
- `gapControlGain`：间距误差对加速度命令的影响。
- `predecessorSpeedGain`：直接前车速度差对加速度命令的影响。
- `bsmDropProbability`：人工 BSM 丢包概率。
- `bsmExtraDelay`：人工 BSM 额外延迟。

如果三条或多条速度曲线几乎完全重合，要看当前比较对象。当前只有 `NoComm` 和 `WithBSM` 两组；如果两组表现接近，说明在当前参数和场景下，通信控制没有明显改变车辆运动，或者 SUMO 原始跟车模型/初始间距已经足够稳定。
