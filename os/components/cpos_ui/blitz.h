#pragma once
#include <stdint.h>

/* The link between Blitz (the PET) and a Hermes Agent with the Hermes Gadget plugin: one WebSocket,
   text only. blitz_core.h has the protocol pieces; this file runs the connection. */

#define BLITZ_EV_REPLY  1   /* a final reply arrived: state.reply holds it */
#define BLITZ_EV_CHANGE 2   /* status, preview, pairing or busy changed: redraw */
#define BLITZ_EV_CLOSED 4   /* the connection ended: state.err says why when it was an error */

typedef struct {
    int open;          /* the socket is up */
    int ready;         /* handshake finished (welcome received) */
    int paired;        /* Hermes accepts this device */
    int busy;          /* a turn is running */
    char pair_code[16];
    char pair_cmd[96]; /* what to run on the Hermes computer to approve */
    char status[64];   /* "thinking..." etc. from Hermes, may be empty */
    char err[96];
    char *reply;       /* current answer, preview while busy; NULL when closed */
} blitz_state_t;

const blitz_state_t *blitz_state(void);
int blitz_configured(void);                    /* a server address is saved */
void blitz_config_get(char *url, int umax, char *token, int tmax);
void blitz_config_set(const char *url, const char *token);
int blitz_connect(void);                       /* 0 ok (state.ready), <0 failed: state.err says why */
unsigned blitz_poll(int ms);                   /* waits up to ms for traffic; returns BLITZ_EV_* flags */
int blitz_send(const char *text);              /* 0 ok */
void blitz_cancel(void);
void blitz_close(void);
