#pragma once
#include "pet_core.h"

/* The PET is an OS feature: the OS counts what apps do through net, netx, ble, lora and http, and the
   screen System > PET shows it. Apps need no changes and see nothing of it. */
void cpos_pet_event(int kind);        /* counts one event (PE_* in pet_core.h); rate limited, cheap, any task */
void cpos_pet_flush(void);            /* writes the PET to flash if it changed */
const pet_data *cpos_pet_data(void);  /* current XP and counters (read only) */
