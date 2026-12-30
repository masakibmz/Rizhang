#pragma once
#include "DesignTokens.h"

// Scrollable tab pages draw in a viewport below the status bar. Their
// content coordinates start at zero, so scrolling cannot consume the inset.
typedef struct {double y,height,top;} RZViewport;
static RZViewport rzViewport(double height,double top,int belowStatusBar){
    double y=belowStatusBar?top:0;
    return (RZViewport){y,hi(0,height-y),top-y};
}
static int layoutChanged(double before,double after){return fabs(after-before)>.5;}
static double formContentHeight(double end,double height,double bottom){
    return hi(height,end+bottom+RZSpaceL);
}

// The tab bar floats over the same surface as the day and calendar lists.
// Preserve the existing viewport for scrolling, hit testing and DayFlight.
typedef struct {double y,height,underlayY;} RZHomeList;
static RZHomeList homeListLayout(double height,double y,double bottom){
    double underlayY=hi(0,height-hi(bottom,80));
    return (RZHomeList){y+1,hi(110,underlayY-y),underlayY};
}

// Header coordinates live in the controller, independent of contentOffset.
enum { RZPageTop=66, RZTopCenter=33, RZActionStep=54,
       RZReportHeading=RZPageTop, RZReportPeriod=44, RZRankHeight=76, RZReportSummary=76, RZSectionHeight=52, RZSectionRadius=RZRadiusCard };
typedef struct {double reel,summaryY,summaryH,split,eyeX,listY;} RZBillLayout;
static RZBillLayout billLayout(double width,double height,double top,double bottom){
    double room=height-hi(bottom,80)-top-RZPageTop;
    int compact=room<380;
    double h=compact?58:64,gap=compact?6:10;
    // A short calendar must still expose one complete scrollable week.
    double reel=lo(256,hi(184,lo(width*.61,height*.295)));
    reel=hi(148,lo(reel,room-h-2*gap-2-146));
    double y=top+RZPageTop+reel+gap;
    double eye=width-2*RZPageInset-RZAction-RZSpaceXS;
    return (RZBillLayout){reel,y,h,(eye+RZSpaceXS)*.5,eye,y+h+gap+2};
}
typedef struct {double all,filter,span;} RZFilterLayout;
static RZFilterLayout billFilterLayout(double width,int active){
    double span=active?86:RZAction,x=width-RZPageInset-span;
    return (RZFilterLayout){x-RZActionStep,x,span};
}
// The selection and its contents use the same row origin. Keep a clear
// gutter on both sides of the time and amount, even on the smallest phone.
enum { RZLineHeight=70, RZLineLimit=80, RZLineTextInset=23, RZMarkInset=10,
       RZMarkGap=4, RZMarkHeight=RZLineHeight-2*RZMarkGap, RZAccentX=3, RZAccentWidth=3 };
typedef struct {double start,title,amountX,amount;} RZRecordColumns;
static RZRecordColumns recordColumns(double width,int timeline){
    double start=timeline?128:67,inset=timeline?RZLineTextInset:RZSpaceL;
    double room=hi(0,width-start-inset-RZSpaceS);
    double amount=lo(120,room*(timeline?.60:.54));
    return (RZRecordColumns){start,room-amount,width-inset-amount,amount};
}
// Reserve the actual amount width. If the category and a useful note
// preview cannot share the first line, the second line spans both columns.
typedef struct {double name,priceX,price,detail,note;} RZTimelineText;
static RZTimelineText timelineText(double width,double name,double price,double note){
    RZRecordColumns c=recordColumns(width,1);
    double right=c.amountX+c.amount;
    double priceW=note?lo(c.amount,price):c.amount;
    double room=right-priceW-RZSpaceS-c.start;
    double spare=room-name-RZSpaceS;
    int inlineNote=note>0&&spare>=lo(56,note);
    return (RZTimelineText){inlineNote?name:room,right-priceW,priceW,
                            note&&!inlineNote?right-c.start:room,inlineNote?spare:0};
}
static double accountWithNoteWidth(double room,double account,double note){
    return note?lo(account,hi(room*.47,room-lo(70,note))):room;
}
// The count and the full-precision amount share a single fixed-height row.
// Preserve the gutter even when a large amount has to shrink to fit.
typedef struct {double count,captionX,valueX,valueWidth;} RZSearchColumns;
static RZSearchColumns searchColumns(double width,double measuredAmount){
    double available=width-2*RZInset,caption=44,gap=6;
    double value=lo(hi(64,measuredAmount+2),available*.67-caption-gap-RZSpaceS);
    double x=width-RZInset-value;
    return (RZSearchColumns){x-RZInset-gap-caption-RZSpaceS,x-gap-caption,x,value};
}
// Both halves scale around their own centers. Spend only the newly freed
// space on horizontal travel so the text gap survives every reel position.
typedef struct {double start,name,amountX,amount,nameShift,amountShift;} RZReceiptColumns;
static RZReceiptColumns receiptColumns(double width){
    double w=width-2*RZInset,x=hi(128,w*.46),start=66;
    double name=x-start-RZSpaceS,amount=w-x-RZPageInset,shift=RZSpaceM;
    return (RZReceiptColumns){start,name,x,amount,shift,lo(width*.135,.125*name+.27*amount-shift)};
}
static double timelineRowY(long row){return RZSectionHeight+row*RZLineHeight;}
static int timelineHasMark(long row,long count){return row>=0&&row<count&&row<RZLineLimit;}
static double timelineOffset(long row,double offset,double height,double limit){
    double y=timelineRowY(row),end=y+RZLineHeight+4;
    if(end>offset+height)offset=end-height;
    else if(y<offset)offset=y-lo(RZSectionHeight,height-RZLineHeight-4);
    return hi(0,lo(limit,offset));
}
static double pageActionsX(double width){return width-RZActionStep-RZAction-RZPageInset;}
typedef struct {double y,title,week,today,actions;} RZHeaderLayout;
static RZHeaderLayout pageHeaderLayout(double width,double scrollY,double top,int day,int away){
    double actions=pageActionsX(width),room=actions-RZPageInset-6;
    double today=day&&away?(room>=204?70:44):0;
    double week=day&&room-today>=170?36:0;
    return (RZHeaderLayout){scrollY+top,room-week-today,week,today,actions};
}
// Both selectors stay in the fixed title bar. The date travels with the plot.
typedef struct {double chartX,chartWidth,scopeX,scopeWidth,nav,graphWidth,graphHeight,cardHeight;} RZMonthTools;
static RZMonthTools monthTools(double w){
    double card=w-2*RZPageInset,segment=lo(108,floor((card-80)*.5));
    double plotH=lo(300,w*.71);
    return (RZMonthTools){w-RZPageInset-segment,segment,w-RZPageInset-2*segment-RZSpaceS,segment,
                          card-3*RZAction-RZSpaceXS,card-2*RZSpaceS,plotH,RZReportPeriod+plotH+RZSpaceS};
}
typedef struct {double textX,name,priceX,price,percentX,track;} RZRankColumns;
static RZRankColumns reportRankColumns(double row){
    double text=52,right=row-18,price=lo(128,(right-text)*.55);
    double percent=right-51;
    return (RZRankColumns){text,right-price-text-6,right-price,price,percent,percent-text-8};
}
typedef struct {double title,x,amount;} RZDetailHeading;
static RZDetailHeading reportHeading(double w,double title,double amount){
    double space=w-2*RZPageInset-RZAction-10;
    double titleW=lo(title,hi(space*.39,space-10-amount));
    return (RZDetailHeading){titleW,RZPageInset+titleW+10,lo(amount,space-titleW-10)};
}
enum { RZCalendarBoth,RZCalendarOut,RZCalendarIn };
typedef struct {double margin,nav,heading,detail,chooser;} RZCalendarTools;
static RZCalendarTools calendarTools(double w){
    double margin=RZPageInset,nav=w-margin-3*RZAction;
    double chooser=w>=375?66:60;
    double detail=nav-margin-chooser-RZSpaceS-RZSpaceM;
    return (RZCalendarTools){margin,nav,detail>=116?82:42,detail,chooser};
}
typedef struct {double height,side,iconY,amountY,line,number,content;int scroll;double numberY;} RZCalendarRows;
static RZCalendarRows calendarRows(double viewport,double cell,long weeks,int both,int icons){
    // Allocate the exact available height before enabling scrolling. When
    // every week fits there must be no tiny draggable remainder.
    double fit=(viewport-4)/weeks;
    int scroll=fit<(icons?(both?58:52):(both?50:46));
    double h=scroll?(both?70:64):lo(96,fit);
    if(!icons){
        double number=h>=54?19:17,line=both?(h>=54?14:13):17;
        double free=h-2-number-(both?2:1)*line;
        double gap=lo(6,free*.34),y=(free-gap)*.42;
        return (RZCalendarRows){h,0,y+number*.5,y+number+gap,line,number,scroll?h*weeks+4:viewport,scroll,y};
    }
    double number=h>=65?18:16,line=both?(h>=67?14:12):16;
    double amountY=h-3-line*(both?2:1);
    double side=lo(23,lo((cell-4)*.5,amountY-number-1));
    return (RZCalendarRows){h,side,(number+amountY-side)*.5,amountY,line,number,scroll?h*weeks+4:viewport,scroll,0};
}
static double reportDetailsOffset(double start){return hi(0,start-RZReportHeading-6);}

// Decide once when the pan starts. Diagonal and vertical drags belong to
// the scroll view, including when the finger starts on a coloured segment.
static int reportHorizontalDrag(CGPoint delta,CGPoint velocity){
    if(fabs(delta.x)+fabs(delta.y)<1)delta=velocity;
    return fabs(delta.x)>1.3*fabs(delta.y);
}
static int backIntent(CGPoint velocity,int reserved,int edge){
    return velocity.x>1.35*fabs(velocity.y)&&(!reserved||edge);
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
