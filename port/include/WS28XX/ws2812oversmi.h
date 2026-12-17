#pragma once
#include <platform.h>
extern uint8_t web_pixels[44*3];
struct CWS2812OverSMI {
    CWS2812OverSMI(unsigned,unsigned){}
    void SetLED(unsigned,unsigned index,u8 r,u8 g,u8 b){
        if(index>=44)return;
        web_pixels[3*index]=r;
        web_pixels[3*index+1]=g;
        web_pixels[3*index+2]=b;
    }
    void Update(){}
};
