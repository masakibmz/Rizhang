#pragma once

// Scrollable tab pages draw in a viewport below the status bar. Their
// content coordinates start at zero, so scrolling cannot consume the inset.
typedef struct {double y,height,top;} RZViewport;
static RZViewport rzViewport(double height,double top,int belowStatusBar){
    double y=belowStatusBar?top:0;
    return (RZViewport){y,hi(0,height-y),top-y};
}

enum { RZReportHeading=0, RZReportTools=66 };
typedef struct {double margin,arrow,next,chartX,chartWidth,actions;} RZMonthTools;
static RZMonthTools monthTools(double w){
    double margin=w>=400?8:4,arrow=w>=400?42:w>=360?36:31;
    double actions=w-(w>=400?119:109),chartWidth=w>=400?92:w>=360?80:66;
    double chartX=actions-chartWidth-(w>=400?15:8);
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
