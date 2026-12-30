/***************************************************************************
///
/// Copyright (c) 2021, 苏州同元软控信息技术有限公司
/// All rights reserved.
///
/// @file           mo_type.h
///
/// @version        v1.0
/// @date           2021/06/23
///
***************************************************************************/

#ifndef MWS_MO_TYPE_H
#define MWS_MO_TYPE_H

#include "config/mw_platform_compiler_config.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef double MoReal;
typedef int MoInteger;
typedef int MoBoolean;
typedef char MoChar;
typedef const char* MoString;
typedef unsigned int MoSize;
typedef unsigned int MoValueReference;
typedef float MoFloat32;
typedef double MoFloat64;
typedef signed char MoInt8;
typedef unsigned char MoUInt8;
typedef short MoInt16;
typedef unsigned short MoUInt16;
typedef int MoInt32;
typedef unsigned int MoUInt32;

#if defined(MW_HAS_STDINT_H)
#include <stdint.h>
typedef int64_t MoInt64;
typedef uint64_t MoUInt64;
#elif defined(MW_HAS_LONG_LONG)
typedef long long MoInt64;
typedef unsigned long long MoUInt64;
#endif

#define moTrue 1
#define moFalse 0

typedef enum { moRealType = 1, moIntegerType, moBooleanType, moStringType } MoBuiltInType;

#ifdef __cplusplus
} /* end of extern "C" { */
#endif

#endif /* MWS_MO_TYPE_H */

/***************************************************************************
//   end of file
***************************************************************************/
