#include "../Source/Analysis.h"
#include <iostream>
#include <stdexcept>
using namespace scope;
static void expect(bool v,const char* why){if(!v)throw std::runtime_error(why);}
int main(){
 for(double sr:{44100.,48000.,96000.}) for(int mode=0;mode<5;++mode){
    Analyzer a;a.prepare(sr);Display d;
    for(int i=0;i<int(sr);++i){
        float l=float(.8*std::sin(2*3.141592653589793*60*i/sr));
        float r=mode==0?l:mode==1?-l:mode==2?0.f:float(.8*std::cos(2*3.141592653589793*60*i/sr));
        if(mode==4)l=r=0;
        a.push(l,r,[&](const Slice& s){d.add(s);});
    }
    auto m=metrics(d.energy[0]);
    if(mode==4){expect(!m.active,"silence");continue;}
    expect(m.active && std::abs(d.hold[0]-.8)<.001,"signal and peak");
    if(mode==0)expect(m.correlation>.999&&m.side<.001&&m.monoDb>-.01,"mono");
    if(mode==1)expect(m.correlation<-.999&&m.side>.999&&m.monoDb< -60,"anti-phase");
    if(mode==2)expect(!m.paired&&std::abs(m.monoDb+3.0103)<.001,"single channel");
    if(mode==3)expect(std::abs(m.correlation)<.04,"quadrature");
 }
 Analyzer a;a.prepare(48000);Display d;
 for(int i=0;i<96000;i++){
    float b=.45f*std::sin(2*3.141592653589793*45*i/48000),h=.45f*std::sin(2*3.141592653589793*9000*i/48000);
    a.push(b+h,-b+h,[&](const Slice& s){d.add(s);});
 }
 expect(metrics(d.energy[0]).correlation<-.95&&metrics(d.energy[5]).correlation>.95,"split-band phase");
 Slice impulse{};impulse.peak[1]=1.2f;impulse.seconds=.004;d.add(impulse);
 expect(d.over[1]&&d.hold[1]>=1.2f,"over latch");d.clearPeaks();expect(!d.over[1]&&d.hold[1]==0,"reset");
 Pipe<4> q;for(int i=0;i<6;++i){Slice s;s.count=i;q.put(s);}Slice s;
 for(int i=0;i<3;++i)expect(q.get(s)&&s.count==i,"fifo order");
 expect(!q.get(s),"fifo bounded");
 std::cout<<"PASS: mono, polarity inversion, hard pan, quadrature, silence, sample peaks, band selectivity, peak reset and FIFO.\n";
}
