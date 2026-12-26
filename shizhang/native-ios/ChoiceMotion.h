#pragma once
// Only the trailing buttons move. All coordinates are relative to the row.
typedef struct {double button,span,threshold;} RZChoiceSize;
typedef struct {double titleWidth,renameX,deleteX,deleteWidth,reveal,stretch;} RZChoicePose;
static RZChoiceSize choiceSize(double w,int canDelete){
    double button=lo(66,hi(50,round(w*.166)));
    double span=(canDelete?button*2+7:button)+10;
    return (RZChoiceSize){button,span,hi(span+48,w*.65)};
}
static RZChoicePose choicePose(double w,double drag,int canDelete,int checked){
    RZChoiceSize s=choiceSize(w,canDelete);
    double reveal=hi(0,lo(s.span,drag)),start=w-reveal;
    double stretch=canDelete?hi(0,lo(1,(drag-s.span)/(s.threshold-s.span))):0;
    double extra=stretch*(s.button+7);
    double textEnd=lo(w-(checked?39:15),start-10);
    return (RZChoicePose){hi(0,textEnd-60),start,start+s.button+7-extra,s.button+extra,reveal,stretch};
}
static int choiceDestination(double w,double drag,double vx,int canDelete){
    RZChoiceSize s=choiceSize(w,canDelete);
    if(canDelete&&drag>=s.threshold&&vx<280)return 2;
    if(vx>330)return 0;
    return drag>s.span*.43||(drag>8&&vx< -300);
}
