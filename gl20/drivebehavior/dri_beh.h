#ifndef __DRI_BEH_H__
#define __DRI_BEH_H__

#include <inttypes.h>

int inst_get_status_TurnWithoutTurnSignal(uint64_t cantime);
int inst_get_status_RapdidlyAccelerate(uint64_t cantime);
int inst_get_status_SharpBend(uint64_t cantime);
int inst_get_status_CoastinNeutral(uint64_t cantime);
int gl20_noti_accelerate(uint64_t cantime);
int gl20_noti_decelerate(uint64_t cantime);
int inst_get_status_RapdidlyAccelerate_N72(uint64_t cantime);
int inst_get_status_SharpBend_N72(uint64_t cantime);
int inst_get_status_CoastinNeutral_N72(uint64_t cantime);
#endif
