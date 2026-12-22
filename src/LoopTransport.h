#pragma once
#include <algorithm>
#include <cmath>
namespace tf {
struct LoopRange { bool enabled=false; double begin=0,end=0; bool valid()const noexcept{return enabled&&std::isfinite(begin)&&std::isfinite(end)&&end>begin+1e-6;} };
struct LoopSegment {double ppq=0;int samples=0;int wrapsBefore=0;bool inside=false;};
class LoopTimeline {
public:
 void reset()noexcept{previousPlaying=false;expected=0;lastBoundary=false;range={};}
 struct Start{bool seek=false;bool wrapped=false;double ppq=0;};
 Start begin(bool playing,double ppq,double inc,LoopRange r,bool hostLooping,int barNumerator=4,int barDenominator=4)noexcept{
  Start st{false,false,ppq};
  const double tol=std::max(1e-8,inc*1.6);
  const bool same=range.valid()&&r.valid()&&std::abs(range.begin-r.begin)<tol&&std::abs(range.end-r.end)<tol;
  if(playing&&previousPlaying){
   if(same&&lastBoundary&&std::abs(ppq-r.begin)<=tol){st.wrapped=true;st.ppq=r.begin;}
   else if(std::abs(ppq-expected)>0.002){
    // A looping host without explicit endpoints: accept only whole-bar back-wrap at the immediately expected boundary.
    const double bar=std::max(0.25,4.0*barNumerator/std::max(1,barDenominator));
    const auto atBar=[&](double q){return std::abs(q-std::round(q/bar)*bar)<=tol;};
    if(hostLooping&&!r.valid()&&ppq<expected-bar+tol&&atBar(ppq)&&atBar(expected)){st.wrapped=true;st.ppq=std::round(ppq/bar)*bar;}
    else st.seek=true;
   }
  }
  previousPlaying=playing;range=r;position=st.ppq;wrapBefore=st.wrapped?1:0;wrapCount=0;lastBoundary=false;
  inside=playing&&r.valid()&&position>=r.begin-tol&&position<r.end;
  if(inside&&position<r.begin)position=r.begin;
  return st;
 }
 LoopSegment next(int proposed,double inc)noexcept{
  LoopSegment seg{position,proposed,wrapBefore,inside};wrapBefore=0;
  if(inside&&inc>0){
    // Host sample quantisation, not floating-point wall-clock: nearest sample is the loop boundary.
    const double remaining=(range.end-position)/inc;
    const int until=remaining<double(proposed)+0.5?std::max(1,(int)std::llround(remaining)):proposed+1;
    if(until<=proposed){
      seg.samples=until;position=range.begin;wrapBefore=1;++wrapCount;lastBoundary=true;
      return seg;
    }
  }
  position+=seg.samples*inc;lastBoundary=false;return seg;
 }
 void finish()noexcept{expected=position;}
 double nextPpq()const noexcept{return position;}
 int cycleCount()const noexcept{return wrapCount;}
private:
 bool previousPlaying=false,lastBoundary=false,inside=false;
 double expected=0,position=0;int wrapBefore=0,wrapCount=0;LoopRange range{};
};
}
