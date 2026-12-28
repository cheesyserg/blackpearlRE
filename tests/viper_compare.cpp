#include "effects/AnalogX.h"
#include "effects/ViPERBass.h"
#include "effects/DiffSurround.h"
#include <cmath>
#include <cstdio>
extern "C" {
void vip_init(unsigned,unsigned,unsigned,unsigned,unsigned);
void vip_delay(int*,unsigned,unsigned);
void vip_run(int*,unsigned,unsigned,unsigned,unsigned);
}
int main(){
 int errors=0;
 for(int rate:{44100,48000,88200,96000})for(int mode=0;mode<7;mode++){
  if(mode==1)continue;
  int model=mode>=3&&mode<6?mode-2:0;
  ViPERBass b;AnalogX a;DiffSurround d;
  b.SetSamplingRate(rate);b.SetProcessMode((ViPERBass::ProcessMode)(mode%3));
  b.SetBassFactor(1.25f);b.SetSpeaker(60);b.SetEnable(mode<3);
  a.SetSamplingRate(rate);a.SetProcessingModel(model?model-1:0);a.SetEnable(model);
  d.SetSamplingRate(rate);d.SetDelayTime(20);d.SetEnable(mode==6);
  vip_init(rate,60,mode<3?125:0,mode==2?1:0,2000);
  double peak=0,sse=0,energy=0;int t=0;
  while(t<rate*2){
    int n=rate/8000+((rate%8000&&t%11)?1:0);
    float audio[24];int data[24];
    for(int i=0;i<n*2;i++){
      double time=double(t+i/2)/rate;
      data[i]=int((.09*sin(6.283185307*time*(i%2?71:47))+.035*cos(6.283185307*time*991))*536870912);
      audio[i]=data[i]/536870912.f;
    }
    d.Process(audio,n);b.Process(audio,n);a.Process(audio,n);
    if(mode==6)for(int i=0;i<n;i++) vip_delay(data+2*i,1,100);
    else vip_run(data,n,rate,mode==2?1:0,model);
    for(int i=0;i<n*2;i++){
      double e=audio[i]-data[i]/536870912.;
      peak=fmax(peak,fabs(e));sse+=e*e;energy+=audio[i]*audio[i];
    }
    t+=n;
  }
  printf("%d mode %d peak %.7g relative RMS %.7g\n",rate,mode,peak,sqrt(sse/energy));
  errors+=!(energy>0 && peak<.003 && sqrt(sse/energy)<.01);
 }
 return errors;
}
