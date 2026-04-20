#pragma once

#include "veins/veins.h"

// 子项目版本号。
// 如果后续需要发布或区分实验分支，可以直接修改这里。
#define VEINS_PROJ_VERSION_MAJOR 0
#define VEINS_PROJ_VERSION_MINOR 1
#define VEINS_PROJ_VERSION_PATCH 0
#define VEINS_PROJ_VERSION_ALPHA 0

// 这里显式要求 Veins 至少是 5.2 系列。
// 当前工程是基于 Veins 5.2/5.3 这一代接口写的，
// 如果底层主项目版本过低，很多头文件和 API 会不兼容。
#if !(VEINS_VERSION_MAJOR == 5 && VEINS_VERSION_MINOR >= 2)
#error Veins version 5.2 or compatible required
#endif

// 下面这个宏用于控制共享库导出/导入。
// 在 Windows 下会展开成 dllexport/dllimport，
// 在 Linux 下通常不会造成额外影响，但保持这个写法是标准做法。
#if defined(VEINS_PROJ_EXPORT)
#define VEINS_PROJ_API OPP_DLLEXPORT
#elif defined(VEINS_PROJ_IMPORT)
#define VEINS_PROJ_API OPP_DLLIMPORT
#else
#define VEINS_PROJ_API
#endif
