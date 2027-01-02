// Four numbers at a time, on the processor of the Mac: the few the game uses.
#pragma once
#include <arm_neon.h>
using __m128 = float32x4_t;
inline __m128 _mm_set1_ps(float a) { return vdupq_n_f32(a); }
inline __m128 _mm_setr_ps(float a, float b, float c, float d) { return {a, b, c, d}; }
inline __m128 _mm_add_ps(__m128 a, __m128 b) { return vaddq_f32(a, b); }
inline __m128 _mm_mul_ps(__m128 a, __m128 b) { return vmulq_f32(a, b); }
inline __m128 _mm_max_ps(__m128 a, __m128 b) { return vmaxq_f32(a, b); }
inline __m128 _mm_min_ps(__m128 a, __m128 b) { return vminq_f32(a, b); }
inline __m128 _mm_loadu_ps(const float* p) { return vld1q_f32(p); }
inline void _mm_storeu_ps(float* p, __m128 a) { vst1q_f32(p, a); }
inline uint32x4_t _mm_cmplt_ps(__m128 a, __m128 b) { return vcltq_f32(a, b); }
inline int _mm_movemask_ps(uint32x4_t a) { return int(vaddvq_u32(vandq_u32(a, uint32x4_t{1, 2, 4, 8}))); }
