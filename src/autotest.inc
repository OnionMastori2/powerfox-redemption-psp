#ifdef AUTOLEVEL
void pf_teststage(int);
#define AUTOTEST {static int n;n++;if(n==3)pf_teststage(AUTOLEVEL);if(n%700==699){static int S=AUTOLEVEL;S=S%8+1;pf_teststage(S);}if(n>200){b=(n/90)&1?B_RIGHT:B_LEFT;if(n%60<8)b|=B_SQU;if(n%77<4)b|=B_CRO;}}
#else
#define AUTOTEST
#endif
