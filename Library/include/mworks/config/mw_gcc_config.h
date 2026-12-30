/****************************************************************
///
/// Copyright (c) 2011-2024, 苏州同元软控信息技术有限公司
///  All rights reserved.
///
///  @file                  mw_gcc_config.h
///  @brief                 gcc编译器配置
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

#ifndef _MW_CONFIG_MW_GCC_CONFIG_H_
#define _MW_CONFIG_MW_GCC_CONFIG_H_

#if __GNUC__ < 2
#error "Unsupport compiler"
#endif

#if __GNUC__ > 3
#define MW_HAS_WCHAR_T
#else
#define MW_LLONG_LITERAL_SUFFIX L
#endif

#define MW_HAS_LONG_LONG

/*#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L
# define MW_HAS_STDINT_H
# define MW_HAS_INTTYPES_H
#endif*/

/* gcc 4.8.1 was the first feature-complete implementation of the 2011 c++ standard. */
#if (__GNUC__ * 10000 + __GNUC_MINOR__ * 100 + __GNUC_PATCHLEVEL__) >= 40801L
/* Has enabled the 2011 c++ standard? */
#if __cplusplus > 199711L
#define MW_SUPPORT_CPP11
#endif
#endif

#endif /*_MW_CONFIG_MW_GCC_CONFIG_H_*/

/***************************************************************************
//   end of file
***************************************************************************/
