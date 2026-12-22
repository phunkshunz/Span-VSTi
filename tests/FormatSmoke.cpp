#include <iostream>
#include <string>
#include <clap/clap.h>
#include <clap/ext/gui.h>
#include <pluginterfaces/base/ipluginbase.h>
#ifdef _WIN32
 #include <windows.h>
#else
 #include <dlfcn.h>
#endif
int main(int argc,char**argv){
 if(argc!=3)return 1;
 #ifdef _WIN32
 auto h=LoadLibraryA(argv[2]);if(!h)return 2;auto sym=[&](const char*n){return reinterpret_cast<void*>(GetProcAddress(h,n));};
 #else
 auto h=dlopen(argv[2],RTLD_NOW|RTLD_LOCAL);if(!h){std::cerr<<dlerror()<<"\n";return 2;}auto sym=[&](const char*n){return dlsym(h,n);};
 #endif
 std::string format=argv[1];int ok=0;
 if(format=="CLAP"){auto* e=static_cast<const clap_plugin_entry_t*>(sym("clap_entry"));if(!e||!e->init(argv[2]))return 3;
 auto* f=static_cast<const clap_plugin_factory_t*>(e->get_factory(CLAP_PLUGIN_FACTORY_ID));if(f&&f->get_plugin_count(f)>0){auto* d=f->get_plugin_descriptor(f,0);ok=d&&std::string(d->id)=="com.phunkshunz.span"&&std::string(d->version)=="2.1.0"&&d->vendor&&std::string(d->vendor)=="Phunkshunz Audio";
 if(d&&d->vendor)std::cout<<"CLAP vendor: "<<d->vendor<<"\n";
 if(ok){clap_host_t host{CLAP_VERSION,nullptr,"SPAN geometry host","Maskinhallen","https://phunkshunzaudio.se","1.0",[](const clap_host_t*,const char*)->const void*{return nullptr;},[](const clap_host_t*){},[](const clap_host_t*){},[](const clap_host_t*){}};
 const auto* pl=f->create_plugin(f,&host,d->id);if(!pl)return 6;if(!pl->init(pl)){pl->destroy(pl);return 7;}
 const auto* gui=static_cast<const clap_plugin_gui_t*>(pl->get_extension(pl,CLAP_EXT_GUI));
 #ifdef _WIN32
 const char* api=CLAP_WINDOW_API_WIN32;
 #elif defined(__APPLE__)
 const char* api=CLAP_WINDOW_API_COCOA;
 #else
 const char* api=CLAP_WINDOW_API_X11;
 #endif
 if(!gui||!gui->is_api_supported(pl,api,false)||!gui->create(pl,api,false)){pl->destroy(pl);return 8;}
 uint32_t w=0,h=0;ok=gui->get_size(pl,&w,&h)&&gui->can_resize(pl)&&w>=780&&w<=1084&&h>=488&&h<=710;
 std::cout<<"CLAP initial "<<w<<"x"<<h<<"\n";
 for(uint32_t wanted:{650u,930u,1800u}){w=wanted;h=wanted*975/1560;ok=ok&&gui->adjust_size(pl,&w,&h)&&w>=780&&w<=1560&&h>=488&&h<=975&&gui->set_size(pl,w,h);uint32_t aw=0,ah=0;ok=ok&&gui->get_size(pl,&aw,&ah)&&aw==w&&ah==h;std::cout<<"CLAP adjust "<<wanted<<" -> "<<w<<"x"<<h<<" -> "<<aw<<"x"<<ah<<"\n";}
 #ifndef __APPLE__
 if(ok){ok=gui->set_scale(pl,1.25);w=650;h=430;ok=ok&&gui->adjust_size(pl,&w,&h)&&w>=975&&w<=1950&&h>=609&&h<=1220&&gui->set_size(pl,w,h);uint32_t aw=0,ah=0;ok=ok&&gui->get_size(pl,&aw,&ah)&&aw==w&&ah==h;std::cout<<"CLAP 125% min "<<w<<"x"<<h<<" actual "<<aw<<"x"<<ah<<"\n";}
 #endif
 gui->destroy(pl);pl->destroy(pl); }}e->deinit();}
 else if(format=="VST3"){
 using FactoryFn=Steinberg::IPluginFactory* (PLUGIN_API*)();
 auto entry=reinterpret_cast<FactoryFn>(sym("GetPluginFactory"));if(!entry)return 9;
 auto* factory=entry();if(!factory)return 10;
 Steinberg::PFactoryInfo info;ok=factory->getFactoryInfo(&info)==Steinberg::kResultOk&&std::string(info.vendor)=="Phunkshunz Audio";
 std::cout<<"VST3 factory vendor: "<<info.vendor<<"\n";factory->release();
 }
 else if(format.rfind("AU:",0)==0)ok=sym(format.substr(3).c_str())!=nullptr; // actual AU factory export from Info.plist
 else return 4;
 #ifdef _WIN32
 FreeLibrary(h);
 #else
 dlclose(h);
 #endif
 std::cout<<format<<(ok?" native entry verified":" native entry FAILED")<<"\n";return ok?0:5;
}
