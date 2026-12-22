
#include "PluginProcessor.h"
#include <iostream>
struct Host:juce::AudioPlayHead{
 PositionInfo pos; juce::Optional<PositionInfo> getPosition() const override{return pos;}
};
int main(){
 juce::ScopedJuceInitialiser_GUI gui;
 // reverse audition, true 24-bit precision (small samples below old PCM16)
 sp::Span slice;for(int i=0;i<256;++i){slice.l.push_back(.4f);slice.r.push_back(.4f);}
 sp::Voice voice;voice.start(&slice,1,1,.5f,256,true);float a[256]{},b[256]{};voice.render(a,b,256);
 float peak=0;for(auto x:a)peak=std::max(peak,std::abs(x));if(peak<.1f)return 1;
 mh::GuldRecorder gold;gold.prepare(1024,1);gold.write(.000001f,-.000002f);
 std::vector<float> l,r;if(gold.copyOut(0,1,l,r)!=1||l[0]!=.000001f||r[0]!=-.000002f)return 2;
 int tested=0;
 for(double rate:{44100.,48000.,96000.}){
   SpanProcessor p;Host host;p.setPlayHead(&host);p.setRateAndBufferSizeDetails(rate,2048);
   p.setParam("guldmin",0); p.setParam("skiva",0);p.setParam("band",0);p.setParam("midispel",1);
   for(int lane=1;lane<sp::kLanes;++lane)p.setParam(sp::lid(lane,"tyst"),1);
   p.prepareToPlay(rate,2048);
   for(int bars:{1,2,4,8,16})for(int block:{64,127,512,1024,2048})for(bool split:{false,true}){
      const double inc=127./60./rate;
      const int64_t cycle=std::llround(bars*4./inc);
      host.pos.setBpm(127.); host.pos.setIsLooping(true);
      host.pos.setLoopPoints(juce::AudioPlayHead::LoopPoints{0.,bars*4.});
      host.pos.setIsPlaying(false); host.pos.setPpqPosition(0.);
      juce::AudioBuffer<float> buf(2,block);juce::MidiBuffer midi;p.processBlock(buf,midi);
      host.pos.setIsPlaying(true);
      // Begin one beat before wrap, then run one beat after it. Also ensure first transport downbeat.
      auto origin=std::max<int64_t>(0,cycle-(int64_t)std::llround(1./inc));
      const auto total=(int64_t)std::llround(2./inc);
      auto startWrite=p.engine.guld.totalWritten();double energy=0;float maxJump=0,last=0;
      for(int64_t done=0;done<total;){
        int64_t phase=(origin+done)%cycle;int n=(int)std::min<int64_t>(block,total-done);
        if(split)n=(int)std::min<int64_t>(n,cycle-phase);
        host.pos.setPpqPosition(phase*inc);
        buf.setSize(2,n,false,false,true);buf.clear();midi.clear();
        p.processBlock(buf,midi);
        for(int i=0;i<n;++i){const float x=buf.getSample(0,i);if(!std::isfinite(x)||std::abs(x)>1.01f)return 3;energy+=x*x;maxJump=std::max(maxJump,std::abs(x-last));last=x;}
        done+=n;
      }
      auto ev=p.engine.guld.eventsIn(startWrite,p.engine.guld.totalWritten());bool down=false;
      for(auto e:ev)if(e.lane==sp::LKick && std::abs((double)(e.pos-startWrite)-(cycle-origin)) < block+sp::Engine::latency()+2)down=true;
      if(!down||energy<1e-4||maxJump>.9f){std::cerr<<"Loop failure "<<rate<<" "<<bars<<" "<<block<<" "<<split<<" events "<<ev.size()<<" jump "<<maxJump<<"\n";return 4;}
      ++tested;
   }
 }
 std::cout<<"PASS reverse; float GULD; "<<tested<<" actual SpanProcessor host loop wrap cases at 127 BPM\n";
}
