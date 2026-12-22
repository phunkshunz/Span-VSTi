#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Reference-only exchange. No machine licences, audio, absolute file paths,
// executable content or arbitrary archive paths are included.
namespace sp::portable
{
constexpr int maxPresets=128;
constexpr int64_t maxState=2*1024*1024,maxBank=32*1024*1024;
inline juce::File root()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Phunkshunz/SPAN/Presets");
}
inline bool validName(const juce::String& s)
{
    return s.isNotEmpty()&&s.length()<=100&&s!="."&&s!=".."&&s==juce::File::createLegalFileName(s)&&!s.containsAnyOf("/\\");
}
inline juce::String fileNameOnly(juce::String path)
{
    path=path.replaceCharacter('\\','/');
    return path.fromLastOccurrenceOf("/",false,false);
}
inline bool portableState(const juce::MemoryBlock& input,juce::MemoryBlock& result)
{
    if(input.getSize()==0 || input.getSize()>maxState)return false;
    auto xml=juce::AudioProcessor::getXmlFromBinary(input.getData(),(int)input.getSize());
    if(!xml||!xml->hasTagName("SPAN"))return false;
    auto state=juce::ValueTree::fromXml(*xml);
    juce::StringArray refs,base;refs.addLines(state.getProperty("bibliotek","").toString());
    for(const auto& r:refs){const auto name=fileNameOnly(r);if(!validName(name)||base.contains(name,true))return false;base.add(name);}
    state.setProperty("bibliotek",base.joinIntoString("\n"),nullptr);
    // Only the known parameter and session document can be exchanged.
    auto clean=state.createXml();if(!clean)return false;
    juce::AudioProcessor::copyXmlToBinary(*clean,result);return result.getSize()>0&&result.getSize()<=maxState;
}
inline bool exportBank(const juce::File& folder,const juce::File& out,juce::String& error)
{
    if(!folder.isDirectory()||out.exists()){error="Choose a new bank file.";return false;}
    auto files=folder.findChildFiles(juce::File::findFiles,false,"*.spanpreset");
    if(files.isEmpty()||files.size()>maxPresets){error="Bank must contain 1–128 SPAN presets.";return false;}
    juce::Array<juce::var> entries;
    for(const auto& f:files){
        if(f.isSymbolicLink()||!validName(f.getFileNameWithoutExtension())||f.getSize()>maxState){error="Invalid preset in folder.";return false;}
        juce::MemoryBlock in,clean;if(!f.loadFileAsData(in)||!portableState(in,clean)){error="Invalid SPAN preset.";return false;}
        auto* e=new juce::DynamicObject();e->setProperty("name",f.getFileNameWithoutExtension());e->setProperty("state",clean.toBase64Encoding());entries.add(juce::var(e));
    }
    auto* data=new juce::DynamicObject();data->setProperty("schema","phunkshunz.span.bank.v1");data->setProperty("name",folder.getFileName());data->setProperty("presets",entries);
    const auto json=juce::JSON::toString(juce::var(data));
    if(json.getNumBytesAsUTF8()>maxBank){error="Bank too large.";return false;}
    if(!out.replaceWithText(json)){error="Cannot write bank.";return false;}return true;
}
inline juce::File importBank(const juce::File& path,const juce::File& destination,juce::String& error)
{
    if(!path.existsAsFile()||path.getSize()<=0||path.getSize()>maxBank){error="Invalid bank size.";return {};}
    auto json=juce::JSON::parse(path);auto* entries=json.getProperty("presets",{}).getArray();
    const auto name=json.getProperty("name","").toString();
    if(json.getProperty("schema","").toString()!="phunkshunz.span.bank.v1"||!validName(name)||!entries||entries->isEmpty()||entries->size()>maxPresets){error="Invalid SPAN bank.";return {};}
    juce::StringArray names;std::vector<std::pair<juce::String,juce::MemoryBlock>> presets;
    for(const auto& e:*entries){
        const auto n=e.getProperty("name","").toString();juce::MemoryBlock raw,clean;
        if(!validName(n)||names.contains(n,true)||!raw.fromBase64Encoding(e.getProperty("state","").toString())||!portableState(raw,clean)){
            error="Invalid or duplicate preset.";return {};
        }
        names.add(n);presets.emplace_back(n,std::move(clean));
    }
    if(!destination.createDirectory().wasOk()){error="Cannot create preset directory.";return {};}
    auto folder=destination.getNonexistentChildFile(name,"",false);
    if(!folder.createDirectory().wasOk()){error="Cannot create new bank folder.";return {};}
    for(auto& e:presets){
        auto file=folder.getChildFile(e.first+".spanpreset");
        if(file.exists()||!file.replaceWithData(e.second.getData(),e.second.getSize())){folder.deleteRecursively();error="Import incomplete; no existing bank changed.";return {};}
    }
    return folder;
}
}
