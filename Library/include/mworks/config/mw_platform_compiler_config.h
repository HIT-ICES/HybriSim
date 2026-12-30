/****************************************************************
///
///  Copyright (c) 2010-2015, 苏州同元软控信息技术有限公司
///  All rights reserved.
///
///  @file                  mw_platform_compiler_config.h
///  @brief                 平台和编译器配置
///
///  @version               v1.0
///  @author                田显钊
///  @date                  2011/12/14
///
///  @version               v1.1
///  @author                田显钊
///  @date                  2018/8/9
///
****************************************************************/

#ifndef _MW_CONFIG_MW_PLATFORM_COMPILER_CONFIG_H_
#define _MW_CONFIG_MW_PLATFORM_COMPILER_CONFIG_H_

/* 编译器判断 */
#if defined _MSC_VER
/*  Microsoft Visual C++ */
#include "mw_visualc_config.h"
#elif defined __GNUC__
#include "mw_gcc_config.h"
#else
#error "Unsupport compiler"
#endif

/* 平台判断 */

#if defined(_WIN32) || defined(__WIN32__) || defined(WIN32)
/* 32位和64位都会定义_WIN32等宏 */
#if defined(_WIN64) || defined(__WIN64__) || defined(WIN64)
#define MW_64BITS_PLATFORM
#elif defined(__x86_64) || defined(__x86_64__) /* mingw-w64 */
#define MW_64BITS_PLATFORM
#endif
#include "mw_windows_config.h"
#elif defined(__VXWORKS__) || defined(__vxworks)
/* TODO(tianxz@20111216): 判断VxWorks是否64位 */
#include "mw_vxworks_config.h"
#elif defined(__QNX__) && defined(__QNXNTO__)
#include "mw_qnx_config.h"
#elif (defined(linux) || defined(__linux) || defined(__linux__) || defined(__GNUC__) || \
       defined(__GLIBC__)) &&                                                           \
    !defined(_CRAYC)
/* 判断Linux是否64位 */
#if defined(__x86_64) || defined(__x86_64__) || defined(__aarch64__) || defined(__loongarch64__)
#define MW_64BITS_PLATFORM
#endif
#include "mw_linux_config.h"
#else
#error "Unsupport platform"
#endif

#endif /*_MW_CONFIG_MW_PLATFORM_COMPILER_CONFIG_H_*/

/***************************************************************************
//   end of file
***************************************************************************/
