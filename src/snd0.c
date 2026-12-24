#include "eng.h"
u16 sndlog[64]; u32 sndn;
void snd_init(void){}
void snd_cmd(u32 c){ sndlog[sndn++&63]=c; }
void audio_int(void){ HWR(0x9c)=0x780; }
