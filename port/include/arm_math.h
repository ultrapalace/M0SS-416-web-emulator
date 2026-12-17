#pragma once
#include <platform.h>
#include <algorithm>
#include <cstdint>
using float32_t=float;
using q15_t=int16_t;
inline void arm_fill_f32(float value,float *buffer,unsigned count){std::fill_n(buffer,count,value);}
inline void arm_float_to_q15(const float *src,q15_t *dst,unsigned count){
    for(unsigned i=0;i<count;i++)dst[i]=std::clamp(int(src[i]*32768),-32768,32767);
}
inline void arm_scale_f32(const float *src,float gain,float *dst,unsigned count){
    for(unsigned i=0;i<count;i++)dst[i]=src[i]*gain;
}
inline void arm_offset_f32(const float *src,float offset,float *dst,unsigned count){
    for(unsigned i=0;i<count;i++)dst[i]=src[i]+offset;
}
inline void arm_mult_f32(const float *a,const float *b,float *dst,unsigned count){
    for(unsigned i=0;i<count;i++)dst[i]=a[i]*b[i];
}
inline void arm_sub_f32(const float *a,const float *b,float *dst,unsigned count){
    for(unsigned i=0;i<count;i++)dst[i]=a[i]-b[i];
}
struct arm_biquad_casd_df1_inst_f32 { unsigned stages; const float *coeffs; float *state; };
inline void arm_biquad_cascade_df1_init_f32(arm_biquad_casd_df1_inst_f32 *filter,unsigned stages,const float *coeffs,float *state){
    *filter={stages,coeffs,state};std::fill_n(state,stages*4,0.0f);
}
inline void arm_biquad_cascade_df1_f32(arm_biquad_casd_df1_inst_f32 *filter,const float *src,float *dst,unsigned count){
    for(unsigned stage=0;stage<filter->stages;stage++){
        auto *c=filter->coeffs+stage*5;
        auto *s=filter->state+stage*4;
        for(unsigned i=0;i<count;i++){
            float in=src[i],out=c[0]*in+c[1]*s[0]+c[2]*s[1]+c[3]*s[2]+c[4]*s[3];
            s[1]=s[0];s[0]=in;s[3]=s[2];s[2]=out;dst[i]=out;
        }
        src=dst;
    }
}
#include "common.h"
inline u32 millis(){return web_clock/1000;}
inline int32_t signed_saturate_rshift(int32_t value,unsigned bits,unsigned shift){
    return std::clamp(value>>shift,-(1<<(bits-1)),(1<<(bits-1))-1);
}
