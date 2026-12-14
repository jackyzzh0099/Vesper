#pragma once
#include <cmath>
#include <algorithm>
#include <cstdint>
namespace art{
using U=uint32_t;
inline double sat(double x){return std::clamp(x,0.,1.);}
inline U mix(U a,U b,double t){
    t=sat(t);U v=0;
    for(int i=0;i<=16;i+=8)v|=U(((a>>i)&255)*(1-t)+((b>>i)&255)*t+.5)<<i;
    return v;
}
inline U emblem(double x,double y){
    double u=std::max(std::abs(x-.5)-.265,0.),v=std::max(std::abs(y-.5)-.265,0.);
    if(u*u+v*v>.235*.235)return 0;
    U c=mix(0x4837a3,0xf69ca2,y*1.5);
    if((x-.54)*(x-.54)+(y-.46)*(y-.46)<.283*.283)c=mix(0xfff7dc,0xffbf82,y);
    if(y>.64-.13*cos(x*4.8))c=mix(0x383085,0x9070ea,x);
    if(y>.80-.37*x*x)c=mix(0x171932,0x302866,x);
    return c|0xff000000;
}
inline double hill(double x,int i){
    return 6*sin(10*x+1.7*i)+4*sin(18*x+4*i)+1.5*sin(51*x+i)+.75*cos(115*x+i)+.28*sin(289*x+i);
}
inline U sky(double x,double y,int seed){
    double dx=(x-.775)*640,dy=y*116-68;
    double d=sqrt(dx*dx+dy*dy);
    U c=mix(0x28264e,0x9a79bd,y*1.35);
    c=mix(c,0xe99595,(y-.44)*2);
    c=mix(c,0xffb688,1.2*exp(-d/68));
    if(seed%1057==5&&y<.53)c=mix(c,0xffeadf,.7);
    c=mix(c,mix(0xfff6d9,0xffcb99,(dy+22)/44),22.7-d);
    for(int i=0;i<4;i++){
        double edge=69+i*10+hill(x,i)-std::abs(dx)*(.14+.03*i)+8*cos(10*x-7.7);
        constexpr U cols[]={0xb57199,0x805f9b,0x494176,0x292a4d};
        c=mix(c,cols[i],(y*116-edge)*1.5);
    }
    double f=sat((x-.20)*2.4);f=f*f*(3-2*f);
    c=mix(0x191a2a,c,f);
    return mix(c,0x12131b,std::pow(y,6));
}
}
