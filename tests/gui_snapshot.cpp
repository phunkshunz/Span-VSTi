
#include "PluginEditor.h"
#include <cstdio>
int main(int argc,char** argv){
 juce::ScopedJuceInitialiser_GUI gui;
 auto dir=juce::File::getCurrentWorkingDirectory().getChildFile(argc>1?argv[1]:"packaged");dir.createDirectory();
 SpanProcessor p;p.setRateAndBufferSizeDetails(48000,512);p.setParam("guldmin",0);p.prepareToPlay(48000,512);
 p.applyPreset(8);juce::AudioBuffer<float> buf(2,512);juce::MidiBuffer midi;
 for(int k=0;k<256;++k){buf.clear();p.processBlock(buf,midi);}
 for(bool en:{true,false}){
 sprak::sattEngelska(en);std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
 for(int w:{780,960,1560}){
 int h=(int)std::lround(w*750./1200.);ed->setSize(w,h);
 for(int i=0;i<3;++i)juce::MessageManager::getInstance()->runDispatchLoopUntil(40);
 auto img=ed->createComponentSnapshot(ed->getLocalBounds(),true,1.f);
 auto f=dir.getChildFile("SPAN-native-"+juce::String(en?"EN":"SV")+"-"+juce::String(w)+"x"+juce::String(h)+".png");f.deleteFile();juce::FileOutputStream os(f);juce::PNGImageFormat png;if(!png.writeImageToStream(img,os))return 1;
 std::printf("Actual editor %dx%d\n",w,h);
 }
 }
 return 0;
}
