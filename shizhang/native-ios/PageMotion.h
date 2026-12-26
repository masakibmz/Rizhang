#pragma once
// A signed offset is shared by the outgoing and incoming content. Velocity
// is in points/second, with positive meaning a movement to the right.
typedef struct {double from,to,began,duration,slope;} RZPageGlide;
static int rzAcross(CGPoint delta,CGPoint velocity){
    if(fabs(delta.x)+fabs(delta.y)<2)delta=velocity;
    return fabs(delta.x)>1.12*fabs(delta.y);
}
static int rzPageIntent(double x,double velocity,double width){
    if(width<=0||fabs(x)<7)return 0;
    double along=x<0?-velocity:velocity;
    // A deliberate reversal near the start cancels the change. A short
    // flick can still cross the threshold without dragging a long distance.
    if(along< -260&&fabs(x)<width*.56)return 0;
    double distance=fabs(x)+lo(42,hi(0,along)*.095);
    return distance>=lo(30,hi(22,width*.068))?(x<0?1:-1):0;
}
static double rzPageOffset(double x,double width){return hi(-width,lo(width,x));}
static RZPageGlide rzPageGlide(double from,double to,double velocity,double width,double now){
    double distance=fabs(to-from),along=(to-from)*velocity>0?fabs(velocity):0;
    double duration=.135+.18*lo(1,distance/hi(1,width));
    if(along>1)duration=lo(duration,hi(.11,2.7*distance/along));
    return (RZPageGlide){from,to,now,duration,lo(3,along*duration/hi(.001,distance))};
}
static double rzPageAt(RZPageGlide g,double time){
    double t=hi(0,lo(1,(time-g.began)/g.duration)),u=1-t;
    return g.to+(g.from-g.to)*u*u*(1+(2-g.slope)*t);
}
