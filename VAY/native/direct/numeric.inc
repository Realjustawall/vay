#include <emmintrin.h>
// Surface int[] values are in [-99999,99999] and len <= 64.
// The full sum and every lane subset fit a signed 32-bit integer.
static int sumBounded(const int* values,int len){
 int i=0,sum=0;
 if(len>=8){
  __m128i lanes=_mm_setzero_si128();
  for(;i+4<=len;i+=4)
   lanes=_mm_add_epi32(lanes,_mm_loadu_si128((const __m128i*)(values+i)));
  lanes=_mm_add_epi32(lanes,_mm_srli_si128(lanes,8));
  lanes=_mm_add_epi32(lanes,_mm_srli_si128(lanes,4));
  sum=_mm_cvtsi128_si32(lanes);
 }
 for(;i<len;i++)sum+=values[i];
 return sum;
}
