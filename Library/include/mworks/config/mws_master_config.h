/***************************************************************************
///
/// Copyright (c) 2021, 苏州同元软控信息技术有限公司
/// All rights reserved.
///
/// @file           mws_master_config.h
///
/// @version        v1.0
/// @date           2021/06/24
///
***************************************************************************/

#ifndef MWS_MASTER_CONFIG_H
#define MWS_MASTER_CONFIG_H

#include "mw_platform_compiler_config.h"

#define MWS_MASTER_API MWS_EXPORT

#if defined(MW_WINDOWS_OS)
#define MWS_EXPORT __declspec(dllexport)
#define MWS_IMPORT __declspec(dllimport)

#define MWS_VISIBILITY_LOCAL

#elif defined(MW_LINUX_OS)

/* GCC 3.3 and later support the visibility attribute. */
#if (__GNUC__ >= 4) || (__GNUC__ == 3 && __GNUC_MINOR__ >= 3)
#define MWS_VISIBILITY_DEFAULT __attribute__((visibility("default")))
#define MWS_VISIBILITY_LOCAL __attribute__((visibility("hidden")))
#else
#define MWS_VISIBILITY_DEFAULT
#define MWS_VISIBILITY_LOCAL
#endif

#define MWS_EXPORT MWS_VISIBILITY_DEFAULT
#define MWS_IMPORT MWS_VISIBILITY_DEFAULT

#elif defined(MW_VXWORKS_OS) || defined(MW_QNX_OS)

/* GCC 3.3 and later support the visibility attribute. */
#if defined(__GNUC__) && ((__GNUC__ >= 4) || (__GNUC__ == 3 && __GNUC_MINOR__ >= 3))
#define MWS_VISIBILITY_DEFAULT __attribute__((visibility("default")))
#define MWS_VISIBILITY_LOCAL __attribute__((visibility("hidden")))
#else
#define MWS_VISIBILITY_DEFAULT
#define MWS_VISIBILITY_LOCAL
#endif

#define MWS_EXPORT MWS_VISIBILITY_DEFAULT
#define MWS_IMPORT MWS_VISIBILITY_DEFAULT

#else
#error MWS_IMPORT, MWS_EXPORT,MWS_VISIBILITY_LOCAL not be defined
#endif

#endif /* MWS_MASTER_CONFIG_H */

/***************************************************************************
//   end of file
***************************************************************************/
