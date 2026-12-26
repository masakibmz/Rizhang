#pragma once
// Arc-length coordinates shared by the ring, intermediate frames and bars.
// u is the fraction of the month's value. v is distance from the centreline.
static const double circle=6.283185307179586;
static double unitRZ(double x){return hi(0,lo(1,x));}
static double interpolate(double a,double b,double t){return a+(b-a)*t;}
static double phaseRZ(double t,double from,double to){
    double p=unitRZ((t-from)/(to-from));return p*p*(3-2*p);
}
static double focusEase(double p){double k=1-p;return 1-k*k*k*(1+1.95*p);}
typedef struct {
    double bend,mid,length,edge,radius,fit,x,y,progress;
} RZRibbon;
static double rzAngle(RZRibbon s,double u){return s.mid+(u-.5)*s.bend;}
static CGPoint rzAt(RZRibbon s,double u,double v){
    if(!s.radius)return (CGPoint){s.x-v,s.y+(.5-u)*s.length};
    double a=rzAngle(s,u);
    return (CGPoint){s.x+s.fit*(s.radius+v)*sin(a),s.y-s.fit*(s.radius+v)*cos(a)};
}
static RZRibbon rzFlat(double cx,double cy,double width,double height){
    return (RZRibbon){0,0,height,width*.5,0,1,cx,cy,1};
}
static RZRibbon rzProject(double w,double h,double cx,double cy,double bw,double bh,double t){
    double scale=h/280;
    if(t>=1)return rzFlat(cx,cy,bw,bh);
    double bend=circle*(1-t),mid=(circle*.5)*(1+.5*t*(2-t));
    double length=interpolate(102*scale*circle,bh,t);
    RZRibbon s={bend,mid,length,interpolate(22*scale,bw*.5,t),length/bend,1,0,0,t};
    if(t<=0){s.x=w*.5;s.y=h*.5;return s;}
    // Exact bounds occur at the endpoints or on a cardinal axis.
    double x1=1e15,y1=1e15,x2=-1e15,y2=-1e15;
    for(int i=-1;i<=5;i++){
        double u=i<0?0:i==5?1:.5+(i*circle*.25-mid)/bend;
        if(u<0||u>1)continue;
        for(int j=-1;j<=1;j+=2){
            CGPoint p=rzAt(s,u,j*s.edge);
            x1=lo(x1,p.x);y1=lo(y1,p.y);x2=hi(x2,p.x);y2=hi(y2,p.y);
        }
    }
    s.fit=lo(1,lo((w-20*scale)/(x2-x1),260*scale/(y2-y1)));
    double dx=(x2-x1)*s.fit*.5+5*scale,dy=(y2-y1)*s.fit*.5+5*scale;
    double slide=phaseRZ(t,.14,1);
    s.x=lo(w-dx,hi(dx,interpolate(w*.5,cx,slide)))-(x1+x2)*s.fit*.5;
    s.y=lo(h-dy,hi(dy,interpolate(h*.5,cy,slide)))-(y1+y2)*s.fit*.5;
    return s;
}
