# Erlangen Random-Traffic Platoon Scenario

## 1. 场景目标

这个版本不再使用 `platoon_loop` 小型测试跑道，而是切换到官方 Veins 的 Erlangen 城市地图，并在地图上同时放入两类车辆：

1. 随机背景交通  
   起点和终点随机，代表社会车辆。
2. 固定四车 platoon  
   车辆 ID 固定为 `car0`、`car1`、`car2`、`car3`，起点和终点固定，用来做有/无通信对比。

这样做的目的，是把实验从“人工小跑道”推进到“真实城市路网 + 建筑物遮挡 + 随机交通干扰”的条件下。

## 2. 地图与障碍物

当前示例直接复用官方 Veins Erlangen 地图：

- [erlangen.net.xml](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/erlangen.net.xml)
- [erlangen.poly.xml](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/erlangen.poly.xml)
- [config.xml](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/config.xml)

其中：

- `erlangen.net.xml` 是路网
- `erlangen.poly.xml` 是建筑物多边形
- `config.xml` 里开启了 `SimpleObstacleShadowing`

这意味着当前通信仿真已经包含：

- 路径损耗
- 传播时延
- 建筑物遮挡阴影

## 3. 路由文件

当前真正使用的路由文件是：

- [erlangen_random_platoon.rou.xml](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/erlangen_random_platoon.rou.xml)

它由脚本自动生成：

- [generate_erlangen_routes.py](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/generate_erlangen_routes.py)

### 背景交通

脚本会在 Erlangen 路网里：

1. 解析可行驶 edge
2. 构建 edge 级有向图
3. 用固定随机种子抽样一批可达路径
4. 为每辆背景车生成一条显式 route

当前默认：

- 背景车数：`180`
- 仿真时长：`600s`
- 随机种子：`20260420`

这样有两个好处：

1. 背景交通是“随机”的
2. 但对同一版代码来说又是“可复现”的

这保证了 `NoComm / WithBSM / WithBSMAndEmergency` 三组实验跑在同一份背景交通上，结果才可比。

### 四车 platoon

四辆车使用固定 route：

- `car0`
- `car1`
- `car2`
- `car3`

它们共用一条固定路径 `platoonRoute`，路径来自官方 Erlangen 示例中的长路线，因此：

- 起点固定
- 终点固定
- 运行路径固定

背景车是随机的，但 platoon 本身是固定的。

## 4. 应用层控制范围

虽然 `ApplicationLayerTest` 会实例化到所有车辆上，但当前代码只让 `car0..car3` 进入 platoon 控制逻辑。

也就是说：

- 背景车：仍按 SUMO 自己的交通规则运行
- platoon 车：参与 BSM/CACC 和紧急消息逻辑

这个过滤逻辑在：

- [ApplicationLayerTest.cc](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/src/veins_proj/ApplicationLayerTest.cc)

## 5. 三种实验模式

主配置文件：

- [omnetpp.ini](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/omnetpp.ini)

当前保留三种模式：

### `NoComm`

- platoon 不发周期状态广播
- 不发紧急消息
- 只靠 SUMO 跟车模型

### `WithBSM`

- platoon 周期发送状态消息
- 后车根据前车 + 头车状态做简化 CACC
- 不触发紧急消息

### `WithBSMAndEmergency`

- 先做 `WithBSM` 的周期状态广播
- 再在头车上触发重复事件
- 头车发送紧急事件消息
- 后车在收到消息后做更快制动

## 6. 如何重新生成路由文件

如果你想换一批随机背景车流，不需要手改 XML，直接重新运行：

```bash
python generate_erlangen_routes.py
```

这会重新生成：

- `erlangen_random_platoon.rou.xml`

如果你希望仍然保持三组实验完全可比，就不要频繁改随机种子。

## 7. 如何运行

编译完 `veins_proj` 后，在 `examples/veins_proj` 下运行：

### 无通信

```bash
../../bin/veins_proj_run -u Qtenv -c NoComm omnetpp.ini
```

### 周期状态广播

```bash
../../bin/veins_proj_run -u Qtenv -c WithBSM omnetpp.ini
```

### 周期状态广播 + 紧急事件

```bash
../../bin/veins_proj_run -u Qtenv -c WithBSMAndEmergency omnetpp.ini
```

## 8. 当前最关键的文件

场景配置：

- [omnetpp.ini](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/omnetpp.ini)
- [Scenario.ned](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/Scenario.ned)

地图与障碍物：

- [erlangen.net.xml](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/erlangen.net.xml)
- [erlangen.poly.xml](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/erlangen.poly.xml)
- [config.xml](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/config.xml)

路线与随机车流：

- [erlangen_random_platoon.rou.xml](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/erlangen_random_platoon.rou.xml)
- [generate_erlangen_routes.py](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/generate_erlangen_routes.py)

应用层逻辑：

- [ApplicationLayerTest.ned](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/src/veins_proj/ApplicationLayerTest.ned)
- [ApplicationLayerTest.h](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/src/veins_proj/ApplicationLayerTest.h)
- [ApplicationLayerTest.cc](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/src/veins_proj/ApplicationLayerTest.cc)
