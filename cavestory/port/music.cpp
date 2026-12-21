// Organya's beats for the platform's reader task (games/common's audio_read: a task below the sound task's priority;
// the PC harness calls it before each buffer it mixes): org_fill (patch 04) makes the next beat outside the mixer.
#include "port.h"

bool org_fill(void);

extern "C" bool port_audio_read(void)
{
    return org_fill();
}
