#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// MASKINHALLEN-temat (från 2026-12-19): krämvita paneler, kolgrå vred och
// tryck, och en egen signalfärg per maskin. En fil för alla maskiner: byt en färg här, så byts den
// överallt. Samma funktionsnamn som den gamla metallpanelen, så att äldre
// maskiner kan ta filen rakt av.
namespace tema {
using juce::Colour;
const Colour chassis {0xff2b2c2e}; // mörk ram runt panelerna
const Colour paper   {0xffece6d9}; // panelyta
const Colour paperHi {0xfff5f1e8};
const Colour paperLo {0xffd9d1c1}; // kant / skugga
const Colour ink     {0xff26262a}; // text och vred
const Colour inkSoft {0xff47433c}; // undertext
const Colour knob    {0xff2a2b2e};
// Maskinens egen signalfärg. Grunden är densamma i alla maskiner; bara de här
// två raderna skiljer sig, så att maskinerna inte blir sterila.
const Colour accent  {0xffa8742a}; // SPÅN: träfärgad ockra som nyhyvlade spån
const Colour accentDk{0xff7f5720};
const Colour screen  {0xff1e1f21}; // skärmar, presetlista
const Colour screenInk{0xffede5d3};
} // namespace tema

namespace tele {
using namespace juce;
using Rect = Rectangle<float>;

// Platt yta med mjuk ton och tunn kant. Används för knappar och skärmar.
inline void metal(Graphics& g, Rect b, Colour c, float corner=3) {
  g.setGradientFill(ColourGradient(c.brighter(.06f),b.getX(),b.getY(),
                                   c.darker(.06f),b.getX(),b.getBottom(),false));
  g.fillRoundedRectangle(b,corner);
  g.setColour(c.getPerceivedBrightness()>.5f ? tema::paperLo.darker(.25f)
                                             : Colours::black.withAlpha(.55f));
  g.drawRoundedRectangle(b.reduced(.5f),corner,1);
}
// Inga skruvar i det nya temat. Finns kvar så att gammal kod kompilerar.
inline void screw(Graphics&,float,float,float){}

// Krämvit panel med liten skugga.
inline void enamel(Graphics& g,Rect b){
  g.setColour(Colours::black.withAlpha(.35f));
  g.fillRoundedRectangle(b.translated(0,2),6);
  g.setGradientFill(ColourGradient(tema::paperHi,b.getX(),b.getY(),
                                   tema::paper,b.getX(),b.getY()+60,false));
  g.fillRoundedRectangle(b,6);
  g.setColour(tema::paperLo);
  g.drawRoundedRectangle(b.reduced(.5f),6,1);
}
// Maskinens namn: stor, fet, kolgrå text på krämvit skylt.
inline void plaque(Graphics& g,Rect b,String title){
  g.setColour(tema::ink);
  g.setFont(FontOptions(b.getHeight()*.92f,Font::bold).withHorizontalScale(.9f));
  g.drawFittedText(title,b.toNearestInt(),Justification::centredLeft,1);
}
// Mörk ram och en krämvit rubrikremsa överst.
inline void chassis(Graphics& g,int w,int h){
  g.fillAll(tema::chassis);
  enamel(g,{6.f,4.f,float(w-12),44.f});
  ignoreUnused(h);
}
// Svart vred, vit visare, streckad skala och orange värdebåge.
inline void dial(Graphics& g,float x,float y,float radius,float angle,float start,float end,Colour accent){
  auto dot=[&](float a,float r){return Point<float>(x+r*std::sin(a),y-r*std::cos(a));};
  g.setColour(tema::ink.withAlpha(.55f));
  for(int k=0;k<=20;k++){
    float a=start+(end-start)*k/20;
    g.drawLine(Line<float>(dot(a,radius*.88f),dot(a,radius*(k%5?.95f:1.f))),k%5?.8f:1.3f);
  }
  Path arc;
  arc.addCentredArc(x,y,radius*.83f,radius*.83f,0,start,angle,true);
  g.setColour(accent);
  g.strokePath(arc,PathStrokeType(std::clamp(radius*.07f,1.4f,2.6f),PathStrokeType::curved,PathStrokeType::rounded));
  float r=radius*.78f;
  g.setColour(Colours::black.withAlpha(.25f));g.fillEllipse(x-r,y-r+2,2*r,2*r);
  g.setGradientFill(ColourGradient(tema::knob.brighter(.35f),x-r*.5f,y-r*.7f,
                                   tema::knob.darker(.4f),x+r*.5f,y+r*.8f,false));
  g.fillEllipse(x-r,y-r,2*r,2*r);
  g.setColour(Colours::black.withAlpha(.6f));g.drawEllipse(x-r,y-r,2*r,2*r,1);
  g.setColour(Colours::white.withAlpha(.10f));
  g.drawEllipse(x-r*.82f,y-r*.82f,r*1.64f,r*1.64f,1);
  g.setColour(tema::paperHi);
  g.drawLine(Line<float>(dot(angle,.18f*r),dot(angle,.92f*r)),std::clamp(r*.13f,1.4f,3.2f));
}
}
