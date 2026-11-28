#pragma once
#include "player.h"

typedef enum { PEARL_REMOVE_FAILED, PEARL_REMOVE_PENDING, PEARL_REMOVE_OK } pearl_remove_result;

/* Call with the decoder detached and exclusive access to card mutations. */
pearl_remove_result pearl_removal_apply(const pearl_library *library, unsigned track);
bool pearl_removal_recover(const char *root);
bool pearl_removal_pending(const char *root);
void pearl_removal_hide(pearl_library *library, unsigned track);
