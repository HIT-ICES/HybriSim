/****************************************************************
///
///  Copyright (c) 2010-2015, 苏州同元软控信息技术有限公司
///  All rights reserved.
///
///  @file                  mw_vxworks_config.h
///  @brief                 VxWorks平台配置
///
///  @version               v1.0
///  @author                田显钊
///  @date                  2017/2/28
///
///  @version               v1.1
///  @author                田显钊
///  @date                  2018/8/9
///
****************************************************************/

#ifndef _MW_CONFIG_MW_VXWORKS_CONFIG_H_
#define _MW_CONFIG_MW_VXWORKS_CONFIG_H_

#ifndef MW_VXWORKS_OS
#define MW_VXWORKS_OS
#endif

#ifdef __cplusplus
#include <cstdlib>
#else
#include <stdlib.h>
#endif

#ifdef MW_HAS_WCHAR_T
#undef MW_HAS_WCHAR_T
#endif

/*#include <version.h>*/
/*#if !defined(_WRS_VXWORKS_MAJOR) || (_WRS_VXWORKS_MAJOR < 5)
#  error "Can not supoort the VxWorks version you're using!"
#endif*/

#if defined(_WRS_VXWORKS_MAJOR)
#if ((_WRS_VXWORKS_MAJOR == 6) && (_WRS_VXWORKS_MINOR >= 9)) || _WRS_VXWORKS_MAJOR > 6
#define MW_HAS_STDINT_H
#define MW_HAS_INTTYPES_H
#endif
#endif

#if defined(__GNUC__) && __GNUC__ < 3
#include <types/vxTypesOld.h> /* for ULONG ect. */
#endif

#endif /*_MW_CONFIG_MW_VXWORKS_CONFIG_H_*/

/***************************************************************************
//   end of file
***************************************************************************/
