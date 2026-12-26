#pragma once
// Same timing and three distinct paths as the reference in dist/record.js.
static double recordClamp(double t){return hi(0,lo(1,t));}
static double recordEase(double t){
    t=recordClamp(t);double u=1-t;return 1-u*u*u*(1+2.15*t);
}
static CGPoint recordPosition(CGPoint a,CGPoint b,double t,int i){
    double arc=sin(t*3.141592653589793);
    return (CGPoint){a.x+(b.x-a.x)*t+arc*(i==0?-19:i==2?10:0),
                     a.y+(b.y-a.y)*t-arc*(i==0?23:i==1?5:0)};
}
static double recordDuration(double from,double to){
    return hi(.155,fabs(to-from)*(to>.5?.500:.420));
}
// Keep the first editable control below the moving price for an opening
// flight from the bottom rows and for the reverse flight back into the list.
static double recordFieldsOffset(double startY,double endY,double progress){
    double rest=1-recordClamp((progress-.23)/.77);
    return hi(35*rest*rest,(startY-endY)*(1-progress));
}
