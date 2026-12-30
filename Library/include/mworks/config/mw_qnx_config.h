/****************************************************************
///
///  Copyright (c) 2010-2015, 苏州同元软控信息技术有限公司
///  All rights reserved.
///
///  @file                  mw_qnx_config.h
///  @brief                 QNX平台配置
///
///  @version               v1.0
///  @author                田显钊
///  @date                  2023/3/24
///
****************************************************************/

#ifndef _MW_TYPES_CONFIG_MW_QNX_CONFIG_H_
#define _MW_TYPES_CONFIG_MW_QNX_CONFIG_H_

#ifndef MW_QNX_OS
#define MW_QNX_OS
#endif

#ifdef __cplusplus
#include <cstdlib>
#else
#include <stdlib.h>
#endif

#if defined(__QNXNTO__)
#define MW_HAS_STDINT_H
#define MW_HAS_INTTYPES_H
#endif

#endif /*_MW_TYPES_CONFIG_MW_QNX_CONFIG_H_*/
