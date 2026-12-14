#include "art.hpp"
#include <cstdio>
#include <vector>
using namespace art;
int main(){
    FILE* f=fopen("light.ico","wb");if(!f)return 1;
    auto put=[&](int n,int count){while(count--){fputc(n&255,f);n>>=8;}};
    int sizes[]={16,20,24,32,40,48,64,128,256};
    put(0,2);put(1,2);put(9,2);
    int pos=6+16*9;
    for(int n:sizes){
        int len=40+n*n*4+4*((n+31)/32)*n;
        put(n,1);put(n,1);put(0,2);put(1,2);put(32,2);put(len,4);put(pos,4);pos+=len;
    }
    for(int n:sizes){
        put(40,4);put(n,4);put(n*2,4);put(1,2);put(32,2);put(0,4);put(n*n*4,4);
        for(int i=0;i<4;i++)put(0,4);
        for(int y=n-1;y>=0;y--)for(int x=0;x<n;x++){
            int a=0,r=0,g=0,b=0;
            for(int j=0;j<4;j++)for(int i=0;i<4;i++){
                U v=emblem((x+(i+.5)/4)/n,(y+(j+.5)/4)/n);
                a+=v>>24;r+=(v>>16)&255;g+=(v>>8)&255;b+=v&255;
            }
            int t=std::max(1,a/255);
            put(b/t,1);put(g/t,1);put(r/t,1);put(a/16,1);
        }
        for(int i=0;i<n*((n+31)/32);i++)put(0,4);
    }
    return fclose(f);
}
