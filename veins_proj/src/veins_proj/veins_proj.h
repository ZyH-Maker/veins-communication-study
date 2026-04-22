#pragma once

// 引入 Veins 主头文件。
// 其中定义了 VEINS_VERSION_MAJOR、VEINS_VERSION_MINOR、OPP_DLLEXPORT 等宏。
#include "veins/veins.h"

// 当前子项目版本号。
// 如果以后需要区分实验代码版本，可以修改这里。
#define VEINS_PROJ_VERSION_MAJOR 0
#define VEINS_PROJ_VERSION_MINOR 1
#define VEINS_PROJ_VERSION_PATCH 0
#define VEINS_PROJ_VERSION_ALPHA 0

// 明确要求 Veins 版本至少为 5.2 系列。
// 当前代码使用的是 Veins 5.2/5.3 常见接口。
// 如果底层 Veins 版本过低，头文件和 API 可能不兼容。
#if !(VEINS_VERSION_MAJOR == 5 && VEINS_VERSION_MINOR >= 2)
#error Veins version 5.2 or compatible required
#endif

// VEINS_PROJ_API 用于控制动态库符号导入/导出。
// - 编译当前子项目库时，VEINS_PROJ_EXPORT 会让类和函数导出。
// - 使用当前子项目库时，VEINS_PROJ_IMPORT 会让类和函数导入。
// - 在 Linux 或静态链接场景下，通常展开为空。
#if defined(VEINS_PROJ_EXPORT)
#define VEINS_PROJ_API OPP_DLLEXPORT
#elif defined(VEINS_PROJ_IMPORT)
#define VEINS_PROJ_API OPP_DLLIMPORT
#else
#define VEINS_PROJ_API
#endif
