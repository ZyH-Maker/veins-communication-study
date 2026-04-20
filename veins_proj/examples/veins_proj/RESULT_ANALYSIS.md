# 结果导出与分析说明

## 导出脚本
当前目录下的脚本：

- [export_results.py](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/export_results.py)
- [plot_results.py](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/plot_results.py)
- [analyze_results.ps1](/c:/Users/zyh/Desktop/new/veins_proj/veins_proj/examples/veins_proj/analyze_results.ps1)

## 当前支持的三组配置

- `NoComm`
- `WithBSM`
- `WithBSMAndEmergency`

## 导出后会生成什么

### CSV
位于：

- `analysis/export/`

文件包括：

- `NoComm_scalars.csv`
- `NoComm_vectors.csv`
- `WithBSM_scalars.csv`
- `WithBSM_vectors.csv`
- `WithBSMAndEmergency_scalars.csv`
- `WithBSMAndEmergency_vectors.csv`

### PNG 图
位于：

- `analysis/plots/`

文件包括：

- `gap_comparison.png`
- `speed_comparison.png`
- `acceleration_comparison.png`
- `emergency_latency.png`
- `summary.csv`

## 这些图分别看什么

### `gap_comparison.png`
用于比较车间距随时间的变化。

关注点：

- 最小车间距
- 波动幅度
- 事件后多久恢复稳定

### `speed_comparison.png`
用于比较不同模式下的速度响应。

关注点：

- 后车是否更早开始减速
- 扰动是否沿车队被放大

### `acceleration_comparison.png`
用于比较加速度是否平滑。

关注点：

- 是否出现尖峰
- 是否有剧烈振荡
- 有通信时是否更平滑

### `emergency_latency.png`
只对 `WithBSMAndEmergency` 有意义。

关注点：

- 每次紧急消息从头车到后车的传播时延
- 哪些后车时延更大

## 当前脚本分析哪些指标

### 向量
- `speed_`
- `gap_`
- `acceleration_`
- `emergencyLatency_`

### 标量
- `statusMessagesSent`
- `statusMessagesReceived`
- `emergencyWarningsSent`
- `emergencyWarningsReceived`
- `meanEmergencyLatency`
- `SentPackets`
- `ReceivedBroadcasts`
- `TotalLostPackets`
- `SNIRLostPackets`

## 如何运行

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

如果你使用 PowerShell，也可以直接：

```powershell
.\analyze_results.ps1
```

## 依赖

### 导出结果
需要：

- `opp_scavetool` 或 `scavetool`

### 画图
需要 Python 的：

- `matplotlib`

如未安装：

```bash
pip install matplotlib
```

## 使用建议
如果你重新跑一轮仿真，建议先清理旧结果和旧图，避免混入历史数据：

```bash
rm -rf results analysis/export analysis/plots
```

然后重新运行三组配置，再导出分析。
