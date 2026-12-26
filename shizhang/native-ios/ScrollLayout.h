#pragma once

// Scrollable tab pages draw in a viewport below the status bar. Their
// content coordinates start at zero, so scrolling cannot consume the inset.
typedef struct {double y,height,top;} RZViewport;
static RZViewport rzViewport(double height,double top,int belowStatusBar){
    double y=belowStatusBar?top:0;
    return (RZViewport){y,hi(0,height-y),top-y};
}

// The four tabs share the same 66pt header below the status bar.
enum { RZPageTop=66, RZTopCenter=33, RZPageInset=20, RZReportHeading=0, RZReportTools=RZPageTop };
static double pageActionsX(double width){return width-100-RZPageInset;}
typedef struct {double margin,arrow,next,chartX,chartWidth,actions;} RZMonthTools;
static RZMonthTools monthTools(double w){
    double margin=5,arrow=w>=400?40:w>=360?35:30;
    double actions=pageActionsX(w),chartWidth=w>=400?90:w>=360?78:61;
    double chartX=actions-chartWidth-(w>=400?14:5);
    return (RZMonthTools){margin,arrow,lo(181,chartX-4-arrow),chartX,chartWidth,actions};
}
static double reportToolsY(double offset){return hi(RZReportHeading,offset);}
static double reportDetailsOffset(double start){return hi(0,start-RZReportTools-6);}

// Decide once when the pan starts. Diagonal and vertical drags belong to
// the scroll view, including when the finger starts on a coloured segment.
static int reportHorizontalDrag(CGPoint delta,CGPoint velocity){
    if(fabs(delta.x)+fabs(delta.y)<1)delta=velocity;
    return fabs(delta.x)>1.3*fabs(delta.y);
}
static int backIntent(CGPoint velocity,int reserved,int edge){
    return fabs(velocity.x)>1.35*fabs(velocity.y)&&(!reserved||(edge&&velocity.x>0));
}
static int backComplete(double dx,double vx,double width){
    return dx>hi(64,width*.22)||(dx>18&&vx>680);
}
typedef struct {double darkness,scale,offset;} RZPageDepth;
static RZPageDepth pageDepth(double covered,double w,double direction,int motion){
    double p=hi(0,lo(1,covered));
    double amount=motion?p:0;
    return (RZPageDepth){.30*p,1-.041*amount,-direction*lo(54,w*.14)*amount};
}
static double sheetTravel(double grip,double drag,double length){
    return hi(0,lo(1,grip-drag/hi(1,length)));
}
static int sheetShouldClose(double covered,double velocity,double size){
    double offset=(1-covered)*size;
    if(velocity< -360)return 0;
    return covered<.62||(offset>20&&velocity>630);
}
