/*
 * host.h - the program's side of the menus (engine/ui/menu.h), and what the
 * player has set, kept in openhellbender.ini.
 */
#ifndef OHB_HOST_H
#define OHB_HOST_H

#include "campaign.h"
#include "draw.h"
#include "input.h"
#include "menu.h"

typedef struct {
    OhbCampaign campaign;
    OhbInput   *input;
    OhbDrawOptions draw;
    int  full_screen, sync, mission;                     /* being flown, or -1 */
    int  changed;                                        /* the picture's settings, since the last look */
    char file[1024];                                     /* where they are kept, or empty */
} OhbHost;

void ohb_host_begin(OhbHost *h, OhbMenuHost *menu, OhbInput *input, const OhbPod *game);
void ohb_host_end(OhbHost *h);                           /* writes the settings */

#endif
