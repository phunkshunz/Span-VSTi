#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Maskinhallen instrument hardware. All dimensions in logical panel units.
namespace tele {
using namespace juce;
using Rect = Rectangle<float>;
inline void metal(Graphics& g, Rect b, Colour c, float corner=3) {
  ColourGradient cg(c.brighter(.11f),b.getX(),b.getY(),c.darker(.24f),b.getRight(),b.getBottom(),false);
  cg.addColour(.46,c);
  g.setGradientFill(cg);
  g.fillRoundedRectangle(b,corner);
  g.setColour(Colours::black.withAlpha(.82f));
  g.drawRoundedRectangle(b.reduced(.5f),corner,1);
  g.setColour(Colour(0x66ede0bb));
  g.drawHorizontalLine(int(b.getY()+1),b.getX()+corner,b.getRight()-corner);
}
inline void screw(Graphics& g,float x,float y,float a){
  g.setColour(Colour(0x90000000));g.fillEllipse(x-4,y-3,8,8);
  g.setGradientFill(ColourGradient(Colour(0xfffce7b4),x-2,y-3,Colour(0xff55412b),x+2,y+3,false));
  g.fillEllipse(x-4,y-4,8,8);
  g.setColour(Colour(0xff362719));
  g.drawLine(x-3*std::cos(a),y-3*std::sin(a),x+3*std::cos(a),y+3*std::sin(a),1.2f);
}
inline void enamel(Graphics& g,Rect b){
  metal(g,b,Colour(0xff45463e),5);
  screw(g,b.getX()+9,b.getY()+9,.8f);
  screw(g,b.getRight()-9,b.getY()+9,-.6f);
}
inline void plaque(Graphics& g,Rect b,String title){
  metal(g,b,Colour(0xffcca96d),4);
  g.setColour(Colour(0xff28251e));
  g.setFont(FontOptions(b.getHeight()*.79f,Font::bold).withHorizontalScale(.84f));
  g.drawFittedText(title,b.reduced(14,1).toNearestInt(),Justification::centred,1);
  screw(g,b.getX()+8,b.getCentreY(),-.6f);screw(g,b.getRight()-8,b.getCentreY(),.7f);
}
inline void chassis(Graphics& g,int w,int h){
  g.fillAll(Colour(0xff201f1b));
  for(int x:{0,w-9}){
    metal(g,{float(x),0,9,float(h)},Colour(0xff714731));
    for(int j:{2,4,7}){
      g.setColour(Colour(0x40ffca89));g.drawVerticalLine(x+j,2,h-2);
    }
  }
}
inline void dial(Graphics& g,float x,float y,float radius,float angle,float start,float end,Colour brass){
  auto dot=[&](float a,float r){return Point<float>(x+r*std::sin(a),y-r*std::cos(a));};
  g.setColour(brass);
  for(int k=0;k<=20;k++){
    float a=start+(end-start)*k/20;
    g.drawLine(Line<float>(dot(a,radius*.84f),dot(a,radius*(k%5?.91f:1.f))),k%5?.85f:1.55f);
  }
  float r=radius*.79f;
  auto disc=[&](float size,Colour hi,Colour lo){
    g.setGradientFill(ColourGradient(hi,x-size*.47f,y-size*.72f,lo,x+size*.5f,y+size*.72f,false));
    g.fillEllipse(x-size,y-size,size*2,size*2);
  };
  g.setColour(Colour(0x80000000));g.fillEllipse(x-r+1,y-r+3,2*r,2*r);
  disc(r,Colour(0xffc7af84),Colour(0xff16130f));
  disc(.93f*r,Colour(0xff615b51),Colour(0xff100f0e));
  Path skirt;
  for(int j=0;j<80;j++){
    float a=j*MathConstants<float>::twoPi/80;
    auto p=dot(a,r*(.82f+.045f*std::cos(10*a)));
    if(j==0)skirt.startNewSubPath(p);else skirt.lineTo(p);
  }
  skirt.closeSubPath();
  g.setColour(Colour(0xff201d18));g.fillPath(skirt);
  g.setColour(Colour(0xff796d5d));g.strokePath(skirt,PathStrokeType(.9f));
  disc(.69f*r,Colour(0xff554f46),Colour(0xff161411));
  g.setColour(Colour(0xfff6e8c6));
  g.drawLine(Line<float>(dot(angle,.23f*r),dot(angle,.95f*r)),std::clamp(r*.11f,1.3f,3.5f));
}
}
