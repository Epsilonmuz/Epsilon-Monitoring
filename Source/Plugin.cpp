#include <juce_audio_processors/juce_audio_processors.h>
#include "Analysis.h"

namespace {
using namespace juce;
using namespace scope;
Colour col(uint32 rgb){return Colour(0xff000000u|rgb);}
const auto bg=col(0x0c1015),card=col(0x151b22),grid=col(0x303a44),ink=col(0xf0f3ed),
           dim=col(0xa0adb6),mint=col(0x6eefd0),blue=col(0x87b6ff),amber=col(0xffc478),red=col(0xff827c);
String db(float x){return x>0.000001f ? String(20*std::log10(x),1) : String::fromUTF8("−∞");}

class Processor final: public AudioProcessor {
public:
    Analyzer analyzer; Pipe<512> pipe; std::atomic<bool> watching{false};
    Processor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true)
                                                .withOutput("Output",AudioChannelSet::stereo(),true)){}
    const String getName() const override{return "Epsilon MasterScope";}
    void prepareToPlay(double sr,int) override{analyzer.prepare(sr);}
    void releaseResources() override{}
    bool isBusesLayoutSupported(const BusesLayout& b) const override{
        return b.getMainInputChannelSet()==AudioChannelSet::stereo() && b.getMainOutputChannelSet()==b.getMainInputChannelSet();
    }
    void processBlock(AudioBuffer<float>& b,MidiBuffer&) override{
        if(!watching.load(std::memory_order_relaxed)||b.getNumChannels()<2)return;
        ScopedNoDenormals guard;
        const auto* l=b.getReadPointer(0);const auto* r=b.getReadPointer(1);
        for(int i=0;i<b.getNumSamples();++i)analyzer.push(l[i],r[i],[this](const Slice& s){pipe.put(s);});
    }
    bool hasEditor()const override{return true;}
    AudioProcessorEditor* createEditor() override;
    bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}
    bool isMidiEffect()const override{return false;}double getTailLengthSeconds()const override{return 0;}
    int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}
    void setCurrentProgram(int)override{} const String getProgramName(int)override{return {};}
    void changeProgramName(int,const String&)override{}
    void getStateInformation(MemoryBlock&)override{}void setStateInformation(const void*,int)override{}
};
class Editor final: public AudioProcessorEditor,private Timer {
    Processor& proc;Display d; TextButton reset{"Reset peaks"};
    double lastData=0;
    void timerCallback() override {
        Slice s;bool fresh=false;
        while(proc.pipe.get(s)){d.add(s);fresh=true;}
        const auto now=Time::getMillisecondCounterHiRes();
        if(fresh)lastData=now;
        else if(now-lastData>100){s={};s.seconds=.004;for(int i=0;i<8;++i)d.add(s);}
        repaint();
    }
public:
    explicit Editor(Processor& p):AudioProcessorEditor(p),proc(p){
        Slice s;while(proc.pipe.get(s)){}
        proc.watching=true;setResizable(true,true);setResizeLimits(760,520,1780,1180);
        reset.onClick=[this]{d.clearPeaks();repaint();};addAndMakeVisible(reset);
        reset.setColour(TextButton::buttonColourId,card);setSize(1020,700);startTimerHz(30);
    }
    ~Editor()override{stopTimer();proc.watching=false;}
    void resized()override{reset.setBounds(getWidth()-125,15,106,30);}
    void paint(Graphics& g) override{
        g.fillAll(bg);
        g.addTransform(AffineTransform::scale(getWidth()/1020.f,getHeight()/700.f));
        auto label=[&](int x,int y,int w,String s,float size,Colour c,bool bold=false){
            g.setColour(c);g.setFont(Font(FontOptions(size,bold?Font::bold:Font::plain)));
            g.drawText(s,x,y,w,int(size*1.5f),Justification::centredLeft,true);};
        auto panel=[&](int x,int y,int w,int h){g.setColour(card);g.fillRoundedRectangle(float(x),float(y),float(w),float(h),10);};
        label(22,12,88,"EPSILON",16,mint,true);label(108,5,430,"MasterScope",30,ink,true);
        panel(18,64,644,237);panel(674,64,328,237);panel(18,314,738,365);panel(768,314,234,365);
        label(36,76,220,"Stereo waveform",18,ink,true);label(545,80,100,"2 s history",13,dim);
        for(int ch=0;ch<2;++ch){
            int mid=149+ch*86;label(32,mid-10,16,ch?"R":"L",13,dim);
            g.setColour(grid);g.drawHorizontalLine(mid,54,644);
            for(int i=0;i<500;++i){
                const auto& s=d.history[(d.next+i)%500];
                g.setColour(s.peak[ch]>=1?red:(ch?blue:mint));
                float x=55+i*1.17f;
                g.drawLine(x,mid-std::clamp(s.hi[ch],-1.f,1.f)*38,x,mid-std::clamp(s.lo[ch],-1.f,1.f)*38+.65f,1.2f);
            }
        }
        label(692,76,220,"Stereo field",18,ink,true);
        const float ox=837,oy=197,k=74;
        g.setColour(grid);g.drawEllipse(ox-k,oy-k,2*k,2*k,1);g.drawLine(ox-k,oy,ox+k,oy);g.drawLine(ox,oy-k,ox,oy+k);
        for(int i=0;i<60;++i){
            const auto& s=d.history[(d.next+440+i)%500];
            g.setColour(mint.withAlpha(.13f+.72f*i/60));
            for(int j=0;j<8;++j){
                float x=std::clamp((s.pointL[j]-s.pointR[j])*.5f,-1.f,1.f);
                float y=std::clamp((s.pointL[j]+s.pointR[j])*.5f,-1.f,1.f);
                g.fillEllipse(ox+k*x-1.5f,oy-k*y-1.5f,3,3);
            }
        }
        label(696,269,300,"Vertical: mono     Horizontal: opposite polarity",12,dim);
        label(35,326,400,"Stereo image by band",20,ink,true);
        label(36,366,140,"BAND",12,dim,true);label(187,366,155,"SIDE ENERGY",12,dim,true);
        label(362,366,157,"L/R CORRELATION",12,dim,true);label(542,366,100,"MONO LOSS",12,dim,true);
        label(650,366,100,"READING",12,dim,true);
        for(int i=0;i<bands;++i){
            int y=392+i*44;auto m=metrics(d.energy[i]);
            auto accent=m.active&&m.paired&&m.correlation<-.15?red:mint;
            g.setColour(grid);g.drawHorizontalLine(y-3,35,736);
            label(36,y-2,125,labels[i],14,ink,true);label(36,y+15,145,ranges[i],12,dim);
            g.setColour(grid);g.fillRect(187,y+15,89,5);g.fillRect(360,y+15,92,5);
            if(!m.active){label(652,y+2,80,"Quiet",13,dim);continue;}
            g.setColour(accent);g.fillRect(187.f,float(y+15),float(89*m.side),5.f);
            label(284,y+1,60,String(m.side*100,0)+"%",14,ink);
            if(m.paired){g.setColour(accent);g.fillEllipse(float(360+46*(1+m.correlation))-3,y+12.f,7,10);}
            label(462,y+1,64,m.paired?String(m.correlation,2):"--",14,ink);
            label(542,y+1,94,m.monoDb < -60 ? ">60 dB" : String(std::abs(m.monoDb),1)+" dB",14,ink);
            label(650,y+1,99,!m.paired?"One side":m.correlation<-.15?"Phase risk":m.side>.35?"Wide":"Focused",13,accent);
        }
        label(786,326,190,"Sample peaks",20,ink,true);label(786,356,180,"dBFS   /   L + R",13,dim);
        for(int ch=0;ch<2;++ch){
            int x=808+ch*90;float level=std::clamp((20*std::log10(std::max(d.peak[ch],1e-9f))+60)/60.f,0.f,1.f);
            for(int j=0;j<30;++j){g.setColour(j<level*30?(j>=28?amber:mint):grid);g.fillRect(x,545-j*5,34,3);}
            label(x,552,42,ch?"R":"L",15,dim,true);label(x-13,575,80,db(d.peak[ch]),18,ink,true);
            label(x-13,607,83,db(d.hold[ch]),15,d.over[ch]?red:dim);
        }
        label(789,641,196,"Held maximum  /  dBFS",12,dim);
    }
};
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
