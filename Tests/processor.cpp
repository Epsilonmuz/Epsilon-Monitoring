#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
int main(){
 juce::ScopedJuceInitialiser_GUI gui;
 std::unique_ptr<juce::AudioProcessor> p(createPluginFilter());
 if(!p||p->getLatencySamples()!=0)return 1;
 for(auto rate:{44100.,48000.,96000.}){
  p->setRateAndBufferSizeDetails(rate,1024);p->prepareToPlay(rate,1024);
  std::unique_ptr<juce::AudioProcessorEditor> ui(p->createEditorIfNeeded());
  if(!ui)return 2;
  for(int n:{1,17,64,511,1024}){
    juce::AudioBuffer<float> b(2,n);
    for(int c=0;c<2;c++)for(int i=0;i<n;i++)b.setSample(c,i,float(std::sin(.31*i+c)*1.1));
    juce::AudioBuffer<float> original;original.makeCopyOf(b);juce::MidiBuffer midi;p->processBlock(b,midi);
    for(int c=0;c<2;c++)if(std::memcmp(b.getReadPointer(c),original.getReadPointer(c),size_t(n)*sizeof(float)))return 3;
  }
  ui.reset();p->releaseResources();
 }
 std::cout<<"PASS: stereo float passthrough with active editor at three rates and five buffer sizes.\n";
}
