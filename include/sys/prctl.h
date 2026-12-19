#ifdef __linux__
#include_next <sys/prctl.h>
#endif
#ifndef PR_SET_VMA
#define PR_SET_VMA 0
#endif
#ifndef PR_SET_VMA_ANON_NAME
#define PR_SET_VMA_ANON_NAME 0
#endif