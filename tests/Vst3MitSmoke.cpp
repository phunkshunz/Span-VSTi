/* Native VST3 SDK lifecycle probe for licensed shipping binaries (no unlock,
   no keys). Tests exact established class IDs, stereo/declared audio buses,
   finite processing, and normal teardown; silence is valid when unlicensed. */
#include <iostream>
#include <string>
#include <array>
#include <vector>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <pluginterfaces/base/ipluginbase.h>
#include <pluginterfaces/vst/ivstcomponent.h>
#include <pluginterfaces/vst/ivstaudioprocessor.h>
#include <pluginterfaces/vst/ivsthostapplication.h>
#include <pluginterfaces/vst/vstspeaker.h>
#ifdef __APPLE__
 #include <CoreFoundation/CoreFoundation.h>
#endif
#ifdef _WIN32
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#else
 #include <dlfcn.h>
#endif
#ifndef PHZ_VST3_CLASS_WORD
 #error Exact prior VST3 class word required
#endif
namespace {
using namespace Steinberg;using namespace Steinberg::Vst;
struct ProbeHost final : IHostApplication {
 uint32 refs=1;
 tresult PLUGIN_API queryInterface(const TUID id,void** obj) override {
  if(!obj)return kInvalidArgument;*obj=nullptr;
  if(FUnknownPrivate::iidEqual(id,INLINE_UID_OF(FUnknown))||FUnknownPrivate::iidEqual(id,INLINE_UID_OF(IHostApplication))){
   *obj=static_cast<IHostApplication*>(this);addRef();return kResultOk;
  }return kNoInterface;
 }
 uint32 PLUGIN_API addRef() override {return ++refs;}
 uint32 PLUGIN_API release() override {return --refs;}
 tresult PLUGIN_API getName(String128 name) override {
  const char title[]="Phunkshunz native VST3 QA";for(unsigned i=0;i<sizeof(title);++i)name[i]=static_cast<unsigned char>(title[i]);return kResultOk;
 }
 tresult PLUGIN_API createInstance(TUID,TUID,void** obj) override {if(obj)*obj=nullptr;return kNoInterface;}
};
struct Storage {
 std::vector<std::array<float,512>> samples;
 std::vector<float*> ptrs;
};
bool buffers(IComponent* c,IAudioProcessor* a,BusDirection dir,std::vector<SpeakerArrangement>& arr,std::vector<Storage>& mem,std::vector<AudioBusBuffers>& bufs){
 const int32 count=c->getBusCount(kAudio,dir);if(count<0||count>32)return false;
 arr.resize(count);
 for(int32 i=0;i<count;++i)if(a->getBusArrangement(dir,i,arr[i])!=kResultOk)return false;
 return true;
}
bool activateBuffers(IComponent* c,BusDirection dir,const std::vector<SpeakerArrangement>& arr,std::vector<Storage>& mem,std::vector<AudioBusBuffers>& bufs){
 mem.resize(arr.size());bufs.resize(arr.size());
 for(size_t i=0;i<arr.size();++i){
  BusInfo info{};if(c->getBusInfo(kAudio,dir,int32(i),info)!=kResultOk||info.channelCount<0||info.channelCount>32)return false;
  const int channels=SpeakerArr::getChannelCount(arr[i]);if(channels<0||channels>32||channels!=info.channelCount)return false;
  if(channels&&c->activateBus(kAudio,dir,int32(i),true)!=kResultOk)return false;
  mem[i].samples.resize(channels);mem[i].ptrs.reserve(channels);
  for(auto& ch:mem[i].samples){
   ch.fill(0.f);if(dir==kInput)for(size_t n=0;n<ch.size();++n)ch[n]=float(.03*std::sin(double(n)*.017));
   mem[i].ptrs.push_back(ch.data());
  }
  bufs[i].numChannels=channels;bufs[i].silenceFlags=0;bufs[i].channelBuffers32=channels?mem[i].ptrs.data():nullptr;
 }
 return true;
}
bool probe(IPluginFactory* factory){
 const TUID expected[3]={
  INLINE_UID(0xABCDEF01,0x9182FAEB,0x50686E6B,PHZ_VST3_CLASS_WORD),
  INLINE_UID(0xABCDEF01,0x1234ABCD,0x50686E6B,PHZ_VST3_CLASS_WORD),
  INLINE_UID(0xABCDEF01,0xC0DEF00D,0x50686E6B,PHZ_VST3_CLASS_WORD)
 };
 if(factory->countClasses()!=3)return false;
 bool seen[3]={false,false,false},found=false;PClassInfo audioClass{};
 for(int32 i=0;i<factory->countClasses();++i){PClassInfo ci{};if(factory->getClassInfo(i,&ci)!=kResultOk)return false;
  bool match=false;for(int k=0;k<3;++k)if(FUnknownPrivate::iidEqual(ci.cid,expected[k])){if(seen[k])return false;seen[k]=true;match=true;}
  if(!match)return false;
  if(std::strcmp(ci.category,kVstAudioEffectClass)==0){audioClass=ci;found=true;}
 }
 if(!found||!seen[0]||!seen[1]||!seen[2])return false;
 std::cout<<"Exact three established VST3 class IDs confirmed"<<std::endl;
 IComponent* c=nullptr;if(factory->createInstance(audioClass.cid,INLINE_UID_OF(IComponent),reinterpret_cast<void**>(&c))!=kResultOk||!c)return false;
 ProbeHost host;bool init=c->initialize(&host)==kResultOk;IAudioProcessor* a=nullptr;
 bool query=init&&c->queryInterface(INLINE_UID_OF(IAudioProcessor),reinterpret_cast<void**>(&a))==kResultOk&&a;
 bool layout=false,activated=false,setupOK=false,active=false,processing=false,finite=false;
 std::vector<SpeakerArrangement> ins,outs;std::vector<Storage> im,om;std::vector<AudioBusBuffers> ib,ob;
 if(query){
  layout=buffers(c,a,kInput,ins,im,ib)&&buffers(c,a,kOutput,outs,om,ob)&&!outs.empty()&&outs[0]==SpeakerArr::kStereo;
  layout=layout&&a->setBusArrangements(ins.empty()?nullptr:ins.data(),int32(ins.size()),outs.data(),int32(outs.size()))==kResultOk;
  activated=layout&&activateBuffers(c,kInput,ins,im,ib)&&activateBuffers(c,kOutput,outs,om,ob);
  ProcessSetup setup{};setup.processMode=kRealtime;setup.symbolicSampleSize=kSample32;setup.maxSamplesPerBlock=512;setup.sampleRate=48000;
  setupOK=activated&&a->setupProcessing(setup)==kResultOk;
  active=setupOK&&c->setActive(true)==kResultOk;processing=active&&a->setProcessing(true)==kResultOk;
  if(processing){
   ProcessData d{};d.processMode=kRealtime;d.symbolicSampleSize=kSample32;d.numSamples=512;d.numInputs=int32(ib.size());d.numOutputs=int32(ob.size());d.inputs=ib.empty()?nullptr:ib.data();d.outputs=ob.data();
   finite=true;
   for(int block=0;block<4;++block){
    finite=finite&&a->process(d)==kResultOk;
    for(const auto& bus:om)for(const auto& ch:bus.samples)for(float x:ch)finite=finite&&std::isfinite(x);
   }
  }
  // Buffer storage lives through normal stop/deactivate below.
 }
 bool stopped=!processing||a->setProcessing(false)==kResultOk;
 bool inactive=!active||c->setActive(false)==kResultOk;
 if(a)a->release();bool ended=init&&c->terminate()==kResultOk;c->release();
 std::cout<<"Lifecycle init="<<init<<" processor="<<query<<" layout="<<layout<<" buses="<<activated<<" setup="<<setupOK<<" active="<<active<<" process="<<processing<<" finite2048="<<finite<<" stop="<<stopped<<" deactivate="<<inactive<<" terminate="<<ended<<std::endl;
 return init&&query&&layout&&activated&&setupOK&&active&&processing&&finite&&stopped&&inactive&&ended;
}
}
int main(int argc,char**argv){
 if(argc!=2)return 1;
 #ifdef _WIN32
 auto h=LoadLibraryA(argv[1]);if(!h)return 2;auto sym=[&](const char*n){return reinterpret_cast<void*>(GetProcAddress(h,n));};
 #else
 auto h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!h){std::cerr<<dlerror()<<std::endl;return 2;}auto sym=[&](const char*n){return dlsym(h,n);};
 #endif
 bool initialized=false,ok=false;using ExitFn=bool(*)();ExitFn exitModule=nullptr;
 #ifdef _WIN32
 auto entry=reinterpret_cast<bool(*)()>(sym("InitDll"));exitModule=reinterpret_cast<ExitFn>(sym("ExitDll"));initialized=entry&&exitModule&&entry();
 #elif defined(__APPLE__)
 auto entry=reinterpret_cast<bool(*)(CFBundleRef)>(sym("bundleEntry"));exitModule=reinterpret_cast<ExitFn>(sym("bundleExit"));
 auto bundlePath=std::filesystem::path(argv[1]).parent_path().parent_path().parent_path().string();
 auto url=CFURLCreateFromFileSystemRepresentation(nullptr,reinterpret_cast<const UInt8*>(bundlePath.data()),bundlePath.size(),true);
 auto bundle=url?CFBundleCreate(nullptr,url):nullptr;if(url)CFRelease(url);
 initialized=entry&&exitModule&&bundle&&entry(bundle);
 #else
 auto entry=reinterpret_cast<bool(*)(void*)>(sym("ModuleEntry"));exitModule=reinterpret_cast<ExitFn>(sym("ModuleExit"));initialized=entry&&exitModule&&entry(h);
 #endif
 if(initialized){
  using FactoryFn=Steinberg::IPluginFactory* (PLUGIN_API*)();auto get=reinterpret_cast<FactoryFn>(sym("GetPluginFactory"));
  auto f=get?get():nullptr;if(f){Steinberg::PFactoryInfo info{};bool vendor=f->getFactoryInfo(&info)==Steinberg::kResultOk&&std::string(info.vendor)=="Phunkshunz Audio";ok=vendor&&probe(f);f->release();}
  const bool exitOK=exitModule();ok=ok&&exitOK;std::cout<<"Native module exit="<<exitOK<<std::endl;
 }
 #ifdef __APPLE__
 if(bundle)CFRelease(bundle);
 #endif
 #ifdef _WIN32
 if(!FreeLibrary(h))ok=false;
 #else
 if(dlclose(h)!=0)ok=false;
 #endif
 std::cout<<"Native module unload returned; "<<(ok?"PASS":"FAIL")<<std::endl;
 return ok?0:5; // process exit must return normally as well
}
