#pragma once
// All these indexes are main-thread state and may retain whole rows.
static void clearLedgerCaches(void){
    cachedAccounts=nil;cachedCatalog=nil;cachedSavings=nil;cachedHistory=nil;
    accountRows=nil;catalogRows=nil;savingsRows=nil;historyRows=nil;historyRemoved=nil;
    accountListBook=nil;allKeysCache=nil;visibleKeysCache=nil;
    orderedRows=nil;datesOrdered=NO;rankRows=nil;rankOrders=nil;
    goalEvents=nil;goalCache=nil;creditRowsSource=nil;creditCache=nil;creditRules=nil;
    paymentRows=nil;paymentTotals=nil;cardPaymentRows=nil;cardPaymentCache=nil;
    windowRows=nil;windowData=nil;windowIncome=NO;
    checkedTrash=nil;oldestTrash=nil;trashExpiryError=nil;
}
