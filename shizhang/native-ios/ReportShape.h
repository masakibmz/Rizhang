#pragma once
// Both scopes share a signed baseline and the same shape. Leave room on
// either side of zero even for a tiny refund beside a much larger expense.
enum { RZChartMonths=12, RZRecentMonths=6, RZPlotTop=64, RZPlotBottom=40 };
typedef struct {double pitch,width,height,zero,unit;} RZBarScale;
typedef struct {double y,height;} RZBarFrame;
static RZBarScale reportScale(double width,double height,int count,double low,double high){
    double pitch=width/count,unit=height/hi(1,high-low);
    double zero=low>=0?height:high<=0?0:lo(height-6,hi(6,high*unit));
    double bar=count==RZRecentMonths?lo(34,pitch*.54):lo(22,pitch*.61);
    return (RZBarScale){pitch,bar,height,zero,unit};
}
static RZBarFrame reportBarFrame(RZBarScale s,double value){
    if(!value)return (RZBarFrame){hi(0,lo(s.height-3,s.zero-1.5)),3};
    double length=lo(value<0?s.height-s.zero:s.zero,hi(5,fabs(value)*s.unit));
    return (RZBarFrame){value<0?s.zero:s.zero-length,length};
}
static long reportColumn(double width,double x,int count){
    return (long)lo(count-1,hi(0,floor(x*count/hi(1,width))));
}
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
    double bend,mid,length,edge,radius,fit,x,y,progress,left,right;
} RZRibbon;
static double rzAngle(RZRibbon s,double u){return s.mid+(u-.5)*s.bend;}
// Thin shares need their full color width. Fade the seam at the inner
// edge, leaving all angular boundaries and tap targets proportional.
static double rzSeamScale(RZRibbon s,double span){
    return phaseRZ(span*s.fit*(s.length-s.edge*s.bend),1.5,6);
}
static CGPoint rzAt(RZRibbon s,double u,double v){
    if(!s.radius)return (CGPoint){s.x-v,s.y+(.5-u)*s.length};
    double a=rzAngle(s,u);
    return (CGPoint){s.x+s.fit*(s.radius+v)*sin(a),s.y-s.fit*(s.radius+v)*cos(a)};
}
static RZRibbon rzFlat(double cx,double cy,double width,double height){
    return (RZRibbon){0,0,height,width*.5,0,1,cx,cy,1,cx-width*.5,cx+width*.5};
}
static RZRibbon rzProject(double w,double h,double cx,double cy,double bw,double bh,double t){
    double scale=h/280;
    if(t>=1-1e-6)return rzFlat(cx,cy,bw,bh);
    double bend=circle*(1-t),mid=(circle*.5)*(1+.5*t*(2-t));
    // Shorten the path before moving it over the other months. The inner
    // radius stays positive even for the shortest visible column.
    double length=interpolate(102*scale*circle,bh,t+.46*t*(1-t));
    RZRibbon s={bend,mid,length,interpolate(22*scale,bw*.5,t),length/bend,1,0,0,t,0,0};
    if(t<=0){s.x=w*.5;s.y=h*.5;s.left=s.x-124*scale;s.right=s.x+124*scale;return s;}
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
    // Also reserve space for the raised wedge and its depth, which
    // disappear as the arc straightens.
    double pad=(4+6*(1-t))*scale;
    double dx=(x2-x1)*s.fit*.5+pad,dy=(y2-y1)*s.fit*.5+pad;
    double center=lo(w-dx,hi(dx,interpolate(w*.5,cx,t)));
    s.x=center-(x1+x2)*s.fit*.5;
    s.y=lo(h-dy,hi(dy,interpolate(h*.5,cy,t)))-(y1+y2)*s.fit*.5;
    s.left=center-(x2-x1)*s.fit*.5;s.right=center+(x2-x1)*s.fit*.5;
    return s;
}

// Integrate a short, bounded acceleration ramp followed by constant speed.
// A reversal keeps the last rendered position and velocity. No delayed
// completions can accidentally commit the previous chart mode.
typedef struct {double position,velocity;} RZChartMotion;
static RZChartMotion rzAdvanceChart(RZChartMotion m,double target,double dt){
    if(m.position==target)return (RZChartMotion){target,0};
    if(dt<=0)return m;
    double speed=target?1.9:-1.9;
    double ramp=lo(dt,fabs(speed-m.velocity)/76);
    double v=m.velocity+lo(76*dt,hi(-76*dt,speed-m.velocity));
    double p=m.position+(m.velocity+v)*.5*ramp+v*(dt-ramp);
    if(p<=0||p>=1)return (RZChartMotion){unitRZ(p),0};
    return (RZChartMotion){p,v};
}

typedef struct {
    double unroll,dial,icons,guides,title,labels;
} RZChartPose;
static RZChartPose rzChartPose(double t,int empty){
    return (RZChartPose){
        phaseRZ(t,.015,.79),
        1-phaseRZ(t,0,empty?.52:.255),
        1-phaseRZ(t,0,.145),
        phaseRZ(t,empty?.22:.45,empty?.62:.82),
        phaseRZ(t,empty?.45:.68,.92),
        phaseRZ(t,empty?.72:.79,1)
    };
}
static double rzColumnRise(double t,long gap,int count,int empty,RZRibbon band,double x,double width){
    double distance=fabs((double)gap)*5/(count-1);
    if(empty)return phaseRZ(t,.24+.022*distance,.79+.02*distance);
    if(!gap)return 1;
    // Reveal distant columns first. Never let them rise through the ribbon.
    double space=hi(band.left-x,x-band.right)-width*.5;
    double clearance=phaseRZ(space,width*.035,width*.32);
    return clearance*phaseRZ(t,.65-.041*(distance-1),.94-.018*(distance-1));
}
