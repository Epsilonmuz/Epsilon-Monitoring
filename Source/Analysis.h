#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace scope {
constexpr int bands = 6;
constexpr double edges[] = {80,200,600,2000,6000};
constexpr const char* labels[] = {"SUB","BASS","LOW MID","MID","PRESENCE","AIR"};
constexpr const char* ranges[] = {"< 80 Hz","80-200 Hz","200-600 Hz","600 Hz-2 kHz","2-6 kHz","> 6 kHz"};
struct Energy {
    double l=0,r=0,c=0;
    void add(double a,double b) { l+=a*a; r+=b*b; c+=a*b; }
    void blend(const Energy& e,double k) { l+=(e.l-l)*k; r+=(e.r-r)*k; c+=(e.c-c)*k; }
};
struct Metrics { bool active,paired; double side,correlation,monoDb; };
inline Metrics metrics(Energy e) {
    const auto total=e.l+e.r;
    const auto fraction=total>0 ? std::clamp(.5-e.c/total,0.,1.) : 0.;
    const bool paired=std::min(e.l,e.r)>std::max(1e-14,total*1e-6);
    return {total>2e-8,paired,fraction,paired?std::clamp(e.c/std::sqrt(e.l*e.r),-1.,1.):0.,
            10.*std::log10(std::max(1e-12,1.-fraction))};
}
struct Filter {
    double b0=0,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
    void setup(double f,double sr,bool high) {
        const auto w=2*3.141592653589793*f/sr, cs=std::cos(w), alpha=std::sin(w)/std::sqrt(2.), a=1+alpha;
        b0=(high?1+cs:1-cs)/(2*a); b1=(high?-2:2)*b0;b2=b0;
        a1=-2*cs/a;a2=(1-alpha)/a;z1=z2=0;
    }
    double run(double x) { const auto y=b0*x+z1; z1=b1*x-a1*y+z2; z2=b2*x-a2*y; return y; }
};
struct Slice {
    std::array<Energy,bands> energy{};
    float lo[2]{},hi[2]{},peak[2]{};
    float pointL[8]{},pointR[8]{};
    int count=0;
    double seconds=0;
};
class Analyzer {
    Filter lower[2][bands],upper[2][bands];
    Slice cur{};
    int n=0;
    double rate=48000;
public:
    void prepare(double sr) {
        rate=std::max(sr,1.);n=std::max(8,int(std::lround(rate*.004)));cur={};
        for(int ch=0;ch<2;++ch) for(int i=0;i<bands;++i) {
            if(i) lower[ch][i].setup(std::min(edges[i-1],.475*rate),rate,true);
            if(i<bands-1) upper[ch][i].setup(std::min(edges[i],.475*rate),rate,false);
        }
    }
    template<class Send> void push(float l,float r,Send&& send) {
        float input[2]={l,r}; double v[2][bands];
        for(int ch=0;ch<2;++ch) {
            const float x=std::isfinite(input[ch])?input[ch]:0;
            cur.lo[ch]=cur.count?std::min(cur.lo[ch],x):x;
            cur.hi[ch]=cur.count?std::max(cur.hi[ch],x):x;
            cur.peak[ch]=std::max(cur.peak[ch],std::abs(x));
            for(int i=0;i<bands;++i) {
                double y=i?lower[ch][i].run(x):x;
                v[ch][i]=i<bands-1?upper[ch][i].run(y):y;
            }
        }
        for(int i=0;i<bands;++i) cur.energy[i].add(v[0][i],v[1][i]);
        // Vary phase within each slice to avoid locking the display to periodic tones.
        const int k=cur.count*8/n;
        cur.pointL[k]=input[0];cur.pointR[k]=input[1];
        if(++cur.count==n) {
            cur.seconds=n/rate;
            for(auto& e:cur.energy){ e.l/=n;e.r/=n;e.c/=n; }
            send(cur);cur={};
        }
    }
};
template<size_t N> class Pipe {
    std::array<Slice,N> data{};
    std::atomic<unsigned> read{0},write{0};
public:
    void put(const Slice& s) {
        auto w=write.load(std::memory_order_relaxed); unsigned next=(w+1)%N;
        if(next==read.load(std::memory_order_acquire))return;
        data[w]=s;write.store(next,std::memory_order_release);
    }
    bool get(Slice& out) {
        auto r=read.load(std::memory_order_relaxed);
        if(r==write.load(std::memory_order_acquire))return false;
        out=data[r];read.store((r+1)%N,std::memory_order_release);return true;
    }
};
struct Display {
    std::array<Slice,500> history{};
    size_t next=0;
    std::array<Energy,bands> energy{};
    float peak[2]{},hold[2]{};
    bool over[2]{};
    void add(const Slice& s) {
        history[next]=s;next=(next+1)%history.size();
        for(int i=0;i<bands;++i)energy[i].blend(s.energy[i],1-std::exp(-s.seconds/.22));
        for(int i=0;i<2;++i){
            peak[i]=std::max(s.peak[i],float(peak[i]*std::exp(-s.seconds/.32)));
            hold[i]=std::max(hold[i],s.peak[i]);
            over[i]|=s.peak[i]>=1.f;
        }
    }
    void clearPeaks(){ for(int i=0;i<2;++i){hold[i]=0;over[i]=false;} }
};
}
