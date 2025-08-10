#pragma once

#ifdef iV_DEBUG

#define iV_DEBUG0(S)										iV_Debug((S))
#define iV_DEBUG1(S,A)									iV_Debug((S),(A))
#define iV_DEBUG2(S,A,B) 								iV_Debug((S),(A),(B))
#define iV_DEBUG3(S,A,B,C)								iV_Debug((S),(A),(B),(C))
#define iV_DEBUG4(S,A,B,C,D)							iV_Debug((S),(A),(B),(C),(D))
#define iV_DEBUG5(S,A,B,C,D,E)						iV_Debug((S),(A),(B),(C),(D),(E))
#define iV_DEBUG6(S,A,B,C,D,E,F)						iV_Debug((S),(A),(B),(C),(D),(E),(F))
#define iV_DEBUG7(S,A,B,C,D,E,F,G)					iV_Debug((S),(A),(B),(C),(D),(E),(F),(G))
#define iV_DEBUG8(S,A,B,C,D,E,F,G,H)				iV_Debug((S),(A),(B),(C),(D),(E),(F),(G),(H))
#define iV_DEBUG9(S,A,B,C,D,E,F,G,H,I)				iV_Debug((S),(A),(B),(C),(D),(E),(F),(G),(H),(I))
#define iV_DEBUG10(S,A,B,C,D,E,F,G,H,I,J) 		iV_Debug((S),(A),(B),(C),(D),(E),(F),(G),(H),(I),(J))
#define iV_DEBUG11(S,A,B,C,D,E,F,G,H,I,J,K) 		iV_Debug((S),(A),(B),(C),(D),(E),(F),(G),(H),(I),(J),(K))
#define iV_DEBUG12(S,A,B,C,D,E,F,G,H,I,J,K,L)	iV_Debug((S),(A),(B),(C),(D),(E),(F),(G),(H),(I),(J),(K),(L))

#else

#define iV_DEBUG0(S)                             __noop(S)
#define iV_DEBUG1(S,A)                           __noop(S, A)
#define iV_DEBUG2(S,A,B)                         __noop(S, A, B)
#define iV_DEBUG3(S,A,B,C)                       __noop(S, A, B, C)
#define iV_DEBUG4(S,A,B,C,D)                     __noop(S, A, B, C, D)
#define iV_DEBUG5(S,A,B,C,D,E)                   __noop(S, A, B, C, D, E)
#define iV_DEBUG6(S,A,B,C,D,E,F)                 __noop(S, A, B, C, D, E, F)
#define iV_DEBUG7(S,A,B,C,D,E,F,G)               __noop(S, A, B, C, D, E, F, G)
#define iV_DEBUG8(S,A,B,C,D,E,F,G,H)             __noop(S, A, B, C, D, E, F, G, H)
#define iV_DEBUG9(S,A,B,C,D,E,F,G,H,I)           __noop(S, A, B, C, D, E, F, G, H, I)
#define iV_DEBUG10(S,A,B,C,D,E,F,G,H,I,J)        __noop(S, A, B, C, D, E, F, G, H, I, J)
#define iV_DEBUG11(S,A,B,C,D,E,F,G,H,I,J,K)      __noop(S, A, B, C, D, E, F, G, H, I, J, K)
#define iV_DEBUG12(S,A,B,C,D,E,F,G,H,I,J,K,L)    __noop(S, A, B, C, D, E, F, G, H, I, J, K, L)

#endif
