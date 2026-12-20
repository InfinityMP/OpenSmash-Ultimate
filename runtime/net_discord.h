/* The player's mastery points from the lobby (net_discord.c). */
#pragma once
#include "net_discord_core.h"

/* GET /mastery/me with the account's lobby ticket on the lobby this game plays on, into *out; blocking, a few seconds
 * at most. 1: it answered. The select screen's panel and the results' tag (hle_mastery_*.c) ask it. 0 off Windows. */
int discord_mastery_fetch(DiscordMastery *out);
