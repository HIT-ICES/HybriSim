/****************************************************************
///
///  Copyright (c) 2010-2015, 苏州同元软控信息技术有限公司
///  All rights reserved.
///
///  @file                  mw_windows_config.h
///  @brief                 Windows平台配置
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

#ifndef _MW_CONFIG_MW_WINDOWS_CONFIG_H_
#define _MW_CONFIG_MW_WINDOWS_CONFIG_H_

#ifndef MW_WINDOWS_OS
#define MW_WINDOWS_OS
#endif

#if defined(__MINGW32__)
#include <_mingw.h>
#endif

#if defined(__MINGW32__) && ((__MINGW32_MAJOR_VERSION > 2) || \
                             ((__MINGW32_MAJOR_VERSION == 2) && (__MINGW32_MINOR_VERSION >= 0)))
#define MW_HAS_STDINT_H
#define MW_HAS_INTTYPES_H
#elif defined(__CYGWIN__) && defined(__GLIBC__) && \
    ((__GLIBC__ > 2) || ((__GLIBC__ == 2) && (__GLIBC_MINOR__ >= 1)))
#define MW_HAS_STDINT_H
#define MW_HAS_INTTYPES_H
#endif

#endif /*_MW_CONFIG_MW_WINDOWS_CONFIG_H_*/

/***************************************************************************
//   end of file
***************************************************************************/
