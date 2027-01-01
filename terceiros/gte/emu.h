#pragma once
#include <stdint.h>
#define ATTR_PRINTF(a,b)
union PAIR {
 uint32_t d;
 int32_t sd;
 struct { uint8_t l,h,h2,h3; } b;
 struct { uint16_t l,h; } w;
 struct { int16_t l,h; } sw;
};
static_assert(sizeof(PAIR)==4);
namespace util {
 inline int64_t sext(int64_t v,int n) {
   return (int64_t)((uint64_t)v << (64-n)) >> (64-n);
 }
}
