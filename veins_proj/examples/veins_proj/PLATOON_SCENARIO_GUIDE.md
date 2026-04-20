# 车队场景说明

## 场景目标
这个示例的目标不是做复杂城市交通，而是做一个可控、可重复的车队通信实验。

当前实验关注：

- 无通信时，后车只靠 SUMO 默认跟车模型反应
- 有周期状态广播时，后车能否更早、更平滑地调整速度
- 再加上紧急事件消息后，突发事件响应是否进一步改善

## 路网结构
当前路网是一个封闭双车道回路，但已经做成了：

- 很长的上下直道
- 很短的左右连接边

目的很明确：

- 让车辆大部分时间运行在直道上
- 减少弯道限速和转弯扰动对车间距分析的干扰

相关文件：

- [platoon_loop.nod.xml](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/platoon_loop.nod.xml)
- [platoon_loop.edg.xml](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/platoon_loop.edg.xml)
- [platoon_loop.netccfg](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/platoon_loop.netccfg)
- [platoon_loop.net.xml](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/platoon_loop.net.xml)

## 车辆与路线
当前场景固定为 4 辆车：

- `car0`：头车
- `car1`
- `car2`
- `car3`

它们都在同一车道出发，并且禁止换道。

路线定义文件：
- [platoon_loop.rou.xml](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/platoon_loop.rou.xml)

这里的 `vType` 没有显式指定 `carFollowModel`，因此 SUMO 默认使用：

- `Krauss`

关键参数是：

- `tau = 1.0`
- `minGap = 2.5`
- `sigma = 0.5`
- `accel = 2.6`
- `decel = 4.5`

## 三种配置

### 1. `NoComm`
只使用 SUMO 默认跟车模型。  
没有无线通信。

### 2. `WithBSM`
所有车辆周期广播状态。  
后车根据“直接前车 + 头车”的状态做简化协同控制。

### 3. `WithBSMAndEmergency`
在 `WithBSM` 的基础上，头车到达指定位置后触发一次事件：

- 头车减速到目标速度
- 广播一条紧急事件消息
- 后车收到后用更快的制动时间响应

## 当前应用层做了什么
应用层文件：

- [ApplicationLayerTest.h](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/src/veins_proj/ApplicationLayerTest.h)
- [ApplicationLayerTest.cc](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/src/veins_proj/ApplicationLayerTest.cc)
- [ApplicationLayerTest.ned](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/src/veins_proj/ApplicationLayerTest.ned)
- [ApplicationLayerTestMessage.msg](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/src/veins_proj/ApplicationLayerTestMessage.msg)

当前实现分三部分：

1. 周期状态广播  
所有车都可能周期发送状态消息

2. 事件触发  
只有头车会在指定道路和指定位置附近触发事件

3. 协同控制  
后车收到周期状态广播后，会计算一个新的目标速度并通过 TraCI 下发给 SUMO

## 为什么不是直接重写 SUMO 跟车模型
当前项目采用的是“应用层通信增强控制”。

也就是：

- SUMO 继续负责底层车辆运动
- Veins 负责真实无线通信过程
- 应用层根据通信结果给 SUMO 一个新的目标速度

这样做的好处是：

- 代码复杂度可控
- 逻辑更清晰
- 容易单独分析通信时延和丢包的影响

## 当前记录了哪些指标
主要结果包括：

- `speed_car*`
- `gap_car*`
- `acceleration_car*`
- `emergencyLatency_car*`

以及标量：

- `statusMessagesSent`
- `statusMessagesReceived`
- `emergencyWarningsSent`
- `emergencyWarningsReceived`
- `meanEmergencyLatency`

## 运行步骤

### 1. 重新生成路网
在 `examples/veins_proj` 目录下：

```bash
netconvert -c platoon_loop.netccfg
```

### 2. 编译项目
在 `veins_proj` 根目录下：

```bash
python3 configure --with-veins=../veins
make
```

### 3. 运行三组实验
在 `examples/veins_proj` 目录下：

```bash
../../bin/veins_proj_run -u Qtenv -c NoComm omnetpp.ini
../../bin/veins_proj_run -u Qtenv -c WithBSM omnetpp.ini
../../bin/veins_proj_run -u Qtenv -c WithBSMAndEmergency omnetpp.ini
```

## 当前最值得看的图
当前版本最建议保留 5 类结果：

1. `gap`
2. `speed`
3. `acceleration`
4. `emergency latency`
5. 状态广播与紧急消息的发送/接收统计

这样可以直接支撑你最核心的结论：

- 通信是否让后车更早反应
- 通信是否让速度和加速度更平滑
- 通信是否改善了最小车间距
- 紧急消息的传播时延有多大
