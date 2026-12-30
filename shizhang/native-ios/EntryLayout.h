#pragma once
#include "DesignTokens.h"
// All dimensions are UIKit points. The navigation bar and bottom safe area
// have already been deducted from the available height.
enum { RZEntryToolbar=44 };
typedef struct {
    double pad,w,head,toolGap,gap,meta,keyGap,keyH,grid,keysY,end;
} RZEntryLayout;
static RZEntryLayout entryLayoutWithTools(double width,double available,int transfer){
    RZEntryLayout s={0};
    s.pad=RZInset;s.w=width-2*s.pad;
    // Allocate the first 44 extra points to the third category row.
    // Larger phones share the remainder between the readout, gutters and keys.
    double spare=hi(0,available-512);
    s.head=44+lo(26,round(spare*.095));
    s.toolGap=2+lo(7,round(spare*.05));
    s.meta=36+lo(10,round(spare*.055));
    s.gap=5+lo(7,round(spare*.04));
    s.keyGap=4+lo(4,round(spare*.018));
    s.keyH=42+lo(16,floor(spare*.065));
    double frame=s.head+RZEntryToolbar+s.toolGap+2*(s.meta+s.gap);
    double keys=4*s.keyH+3*s.keyGap;
    s.grid=hi(transfer?160:116,available-frame-keys);
    s.keysY=frame+s.grid;s.end=s.keysY+keys;
    return s;
}
typedef struct {double selector,tool,rateX,rateWidth;} RZCaptureBar;
static RZCaptureBar captureBarLayout(double width,int foreign,int capture){
    double selector=lo(90,74+(width-288)*.15);
    double tool=capture?(foreign?RZEntryToolbar:(width-selector)*.5):0;
    double x=selector+2*tool;
    return (RZCaptureBar){selector,tool,x,foreign?width-x:0};
}
typedef struct {double content,offset;int lifted,place;} RZEntryScroll;
static RZEntryScroll entryScroll(double height,double bottom,double contentEnd,double metaEnd,
                                double keyboard,int focused,int wasLifted){
    int visible=focused&&keyboard>0&&keyboard<height-bottom-.5;
    double offset=visible?hi(0,metaEnd+9-keyboard):0;
    double content=hi(height+offset,contentEnd+hi(10,bottom));
    // Restore the keyboard's displacement exactly once. Short phones can
    // still scroll a tall transfer form manually after the keyboard closes.
    return (RZEntryScroll){content,offset,offset>0,wasLifted||offset>0||content<=height};
}
typedef struct {double x,y,w,h;} RZKeyFrame;
static RZKeyFrame keyFrame(double width,double height,double gap,int index){
    double col=(width-3*gap)/4;
    return (RZKeyFrame){index%4*(col+gap),index/4*(height+gap),col,height};
}
enum { RZPartSheetHeight=436,RZPartKeysY=154,RZPartGap=6 };
static RZKeyFrame partKeyFrame(double width,double available,int index){
    double h=lo(52,hi(44,floor((available-RZPartKeysY-3*RZPartGap-16)/4)));
    RZKeyFrame f=keyFrame(width,h,RZPartGap,index);
    f.y+=RZPartKeysY;
    if(index==11)f.h=h*2+RZPartGap;
    return f;
}
// The note starts at 41, followed by a 5pt gap, optional badges and the
// existing 55pt photo target. Leave at least 63pt for typing on a phone.
typedef struct {double note,flag,tags;} RZEntryBadges;
static RZEntryBadges entryBadges(double width,double flagText,double tagText){
    double room=lo(178,hi(0,width-164));
    double flag=flagText>0?lo(hi(0,room-(tagText>0?48:0)),hi(52,flagText+16)):0;
    double tags=tagText>0?lo(room-flag,hi(48,tagText+16)):0;
    return (RZEntryBadges){hi(1,width-101-flag-tags),flag,tags};
}
typedef struct {
    long cols,rows,visible;
    double inset,cellW,cellH,icon,caption,gutter;
} RZCategoryGrid;
static RZCategoryGrid entryGrid(RZEntryLayout s,long count){
    RZCategoryGrid g={0};
    g.inset=s.grid<220?5:7;
    double h=s.grid-2*g.inset;
    long maxRows=(long)lo(4,hi(3,floor(h/(s.w<330?57:61))));
    if(s.grid<160)maxRows=2;
    // "All" takes one normal slot, including on a partial last row.
    long slots=count+1;
    g.cols=(slots<=4*maxRows&&(slots%4==0||(count>=12&&count<=15)))?4:5;
    g.visible=(long)lo(count,g.cols*maxRows-1);
    g.rows=(g.visible+g.cols)/g.cols;
    g.cellW=(s.w-2*g.inset)/g.cols;
    g.cellH=h/g.rows;
    g.caption=s.w<318||g.cellH<56?16:18;
    g.gutter=g.cellH<60?2:g.cellH<71?4:5;
    g.icon=lo(36,lo(g.cellW*.54,hi(24,round(g.cellH*.46))));
    return g;
}
static double entryCellX(RZCategoryGrid g,long index){
    // A partial last row starts on exactly the same column as all other rows.
    return g.inset+index%g.cols*g.cellW;
}
// Recycle one horizontal band of choices at a time in the detail sheet.
typedef struct {long cols;double cell,row,icon;} RZDetailGrid;
static RZDetailGrid detailGrid(double w){
    long cols=w>=368?5:w>=302?4:3;
    double cell=(w-12)/cols;
    return (RZDetailGrid){cols,cell,100,lo(44,cell*.56)};
}
static long detailBands(RZDetailGrid g,long count){return (count+g.cols-1)/g.cols;}
static double transferIconSide(double height){return lo(52,height*.26);}
static double transferButtonSide(double height){return lo(56,hi(48,height*.17));}
static double transferRowCenter(double h){
    return lo(h*.25,(h-transferButtonSide(h))*.5-(h<210?23:28));
}
static double transferArrowAngle(double progress){return 180*progress;}
// Let the amount borrow space from the category. The chevron belongs to
// the visible end of the caption, even for a two-character category.
typedef struct {
    double icon,name,caret,amountX;
} RZReadout;
static RZReadout entryReadout(RZEntryLayout s,double name,double price,int dropdown){
    double arrow=dropdown?18:0;
    double natural=lo(46,s.head*.70);
    double icon=lo(natural,hi(32,natural-(price-s.w*.52)*.38));
    double room=hi(icon+8+36+arrow,s.w-price-12);
    double title=lo(name,lo(s.w*.53,room)-icon-8-arrow);
    double edge=icon+8+title;
    return (RZReadout){icon,title,edge+3,edge+arrow+10};
}
