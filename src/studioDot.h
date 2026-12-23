#pragma once
#include <immintrin.h>
namespace StudioDot {
// Only this leaf requires AVX2/FMA. The rest of Studio targets baseline x64.
#ifdef STUDIO_FORCE_SSE2
inline constexpr bool fast=false;
#else
inline const bool fast=__builtin_cpu_supports("avx2")&&__builtin_cpu_supports("fma");
#endif
template<int L,int mode>
__attribute__((target("avx2,fma"))) float wide(const float* x,const float* w,float bias){
 __m256 a=_mm256_setzero_ps(),b=a;
 int j=0;
 if constexpr(mode==0){
  for(;j+15<L;j+=16){
   a=_mm256_fmadd_ps(_mm256_loadu_ps(x+j),_mm256_loadu_ps(w+j),a);
   b=_mm256_fmadd_ps(_mm256_loadu_ps(x+j+8),_mm256_loadu_ps(w+j+8),b);
  }
  a=_mm256_add_ps(a,b);
 }else for(;j+7<L;j+=8)a=_mm256_fmadd_ps(_mm256_loadu_ps(x+j),_mm256_loadu_ps(w+j),a);
 float y[8];_mm256_storeu_ps(y,a);
 if constexpr(mode==0){bias+=(y[0]+y[4]+y[1]+y[5]);bias+=(y[2]+y[6]+y[3]+y[7]);}
 if constexpr(mode==1)for(float z:y)bias+=z;
 if constexpr(mode==2)bias+=((y[0]+y[4])+(y[1]+y[5]))+((y[2]+y[6])+(y[3]+y[7]));
 for(;j<L;j++)bias+=w[j]*x[j];
 return bias;
}
template<int mode=1,int L>
inline float dot(const float (&w)[L],const float* x,float bias){
 if(fast)return wide<L,mode>(x,w,bias);
 __m128 a=_mm_setzero_ps(),b=a;
 int j=0;
 for(;j+7<L;j+=8){
  a=_mm_add_ps(a,_mm_mul_ps(_mm_loadu_ps(x+j),_mm_loadu_ps(w+j)));
  b=_mm_add_ps(b,_mm_mul_ps(_mm_loadu_ps(x+j+4),_mm_loadu_ps(w+j+4)));
 }
 float y[4];_mm_storeu_ps(y,_mm_add_ps(a,b));
 bias+=(y[0]+y[1])+(y[2]+y[3]);
 for(;j<L;j++)bias+=w[j]*x[j];
 return bias;
}
}
