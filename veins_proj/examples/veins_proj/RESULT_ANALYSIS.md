# Result Analysis

## 1. 当前分析针对什么场景

当前分析脚本针对的是：

- 官方 Erlangen 城市地图
- 随机背景交通
- 固定四车 platoon
- 三组配置：
  - `NoComm`
  - `WithBSM`
  - `WithBSMAndEmergency`

重点不再是旧的 `platoon_loop` 小跑道，而是：

- 城市道路
- 建筑物遮挡
- 随机社会车辆干扰
- 固定 platoon 车队通信对比

## 2. 导出脚本

当前目录下的分析脚本有：

- [export_results.py](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/export_results.py)
- [plot_results.py](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/plot_results.py)
- [analyze_results.ps1](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/analyze_results.ps1)

## 3. 导出后会生成什么

### CSV

输出目录：

- `analysis/export/`

文件包括：

- `NoComm_scalars.csv`
- `NoComm_vectors.csv`
- `WithBSM_scalars.csv`
- `WithBSM_vectors.csv`
- `WithBSMAndEmergency_scalars.csv`
- `WithBSMAndEmergency_vectors.csv`

### 图和汇总

输出目录：

- `analysis/plots/`

文件包括：

- `gap_comparison.png`
- `speed_comparison.png`
- `acceleration_comparison.png`
- `emergency_latency.png`
- `gap_event_1.png`, `speed_event_1.png`, `acceleration_event_1.png` 等事件窗口图
- `summary_scalars.csv`
- `platoon_kpis.csv`

## 4. 这些图分别看什么

### `gap_comparison.png`

比较四辆 platoon 车在三种模式下的净车间距。

重点看：

- `car1 / car2 / car3` 的最小车间距
- `WithBSM` 是否比 `NoComm` 更稳定
- `WithBSMAndEmergency` 是否在突发事件后维持更安全的车间距

### `speed_comparison.png`

比较速度响应。

重点看：

- 头车触发事件后，后车多久开始反应
- 有通信时是否比无通信更早变化

### `acceleration_comparison.png`

比较加速度平滑性。

重点看：

- 是否存在尖峰
- 曲线是否振荡
- `WithBSM` 是否比 `NoComm` 更平滑

### `emergency_latency.png`

只对 `WithBSMAndEmergency` 有意义。

重点看：

- 紧急消息传播时延
- 哪些 platoon 车收到了紧急消息
- 紧急消息是否在多个事件时刻都被成功接收

### `*_event_*.png`

这是当前版本最重要的新增内容。

这些图不再只画全程，而是围绕每次紧急事件自动截取时间窗口。

原因：

- 在 600 秒随机城市交通里，全程图很容易把事件差异淹没
- 事件窗口图更适合直接比较 `WithBSM` 和 `WithBSMAndEmergency`

## 5. 汇总 CSV 里看什么

### `summary_scalars.csv`

只保留关键信息：

- `statusMessagesSent`
- `statusMessagesReceived`
- `emergencyWarningsSent`
- `emergencyWarningsReceived`
- `meanEmergencyLatency`
- `SentPackets`
- `ReceivedBroadcasts`
- `TotalLostPackets`
- `SNIRLostPackets`

### `platoon_kpis.csv`

这是新增的 platoon 指标汇总，按：

- `config`
- `vehicle`
- `metric`
- `statistic`

组织。

当前会汇总：

- `gap` 的最小值和均值
- `speed` 的最小值、最大值、均值
- `acceleration` 的最小值、最大值、平均绝对值
- `emergencyLatency` 的最小值、最大值、均值

这个文件更适合直接做表格或论文中的 KPI 对比。

## 6. 如何运行

### Linux / Instant Veins

```bash
python3 ./export_results.py
python3 ./plot_results.py
```

### Windows PowerShell

```powershell
python .\export_results.py
python .\plot_results.py
```

如果想一键执行，也可以：

```powershell
.\analyze_results.ps1
```

## 7. 依赖

### 导出结果

需要：

- `opp_scavetool` 或 `scavetool`

### 画图

需要 Python 包：

- `matplotlib`

如果未安装：

```bash
pip install matplotlib
```

## 8. 使用建议

每次重新跑实验前，建议先清理旧结果，避免旧图和旧 CSV 混进来：

```bash
rm -rf results analysis/export analysis/plots
```

Windows PowerShell：

```powershell
Remove-Item .\results -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item .\analysis\export -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item .\analysis\plots -Recurse -Force -ErrorAction SilentlyContinue
```
