/****************************************************************
///
///  Copyright (c) 2010-2015, 苏州同元软控信息技术有限公司
///  All rights reserved.
///
///  @file                  mw_visualc_config.h
///  @brief                 vc编译器配置文件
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

#ifndef _MW_CONFIG_MW_VISUALC_CONFIG_H_
#define _MW_CONFIG_MW_VISUALC_CONFIG_H_

#if _MSC_VER < 1200
#error "Unsupport compiler"
#endif

#if defined(_NATIVE_WCHAR_T_DEFINED) || defined(_WCHAR_T_DEFINED)
#define MW_HAS_WCHAR_T
#endif

#if (_MSC_VER >= 1200)
#define MW_HAS_MS_INT64
#endif
#if ((_MSC_VER >= 1310) && defined(_MSC_EXTENSIONS)) || (_MSC_VER >= 1400)
#define MW_HAS_LONG_LONG
#else
#define MW_NO_LONG_LONG
#endif

#if _MSC_VER >= 1600
#define MW_HAS_STDINT_H
#endif

#if _MSC_VER >= 1800
#define MW_HAS_INTTYPES_H
#endif

/*visual studio 2017*/
#if _MSC_VER >= 1910
#define MW_SUPPORT_CPP11
#endif

#ifdef _DEBUG
#define MW_DEBUG_VER
#endif

#endif /*_MW_CONFIG_MW_VISUALC_CONFIG_H_*/

/***************************************************************************
//   end of file
***************************************************************************/
