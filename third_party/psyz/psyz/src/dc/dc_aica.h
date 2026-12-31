// SPU voices on AICA channels (dc_aica.c), called from psyz_spu.c and
// dc_audio.c with the audio lock held.
#ifndef DC_AICA_H
#define DC_AICA_H

// 0: every voice through the software mixer, as before.
#ifndef DC_AICA_VOICES
#define DC_AICA_VOICES 1
#endif

int DcAica_Init(const int stream_ch[2]);    // after snd_stream_init and the stream; 0: no hardware voices
void DcAica_Enable(int on);                 // audible or not; the envelopes always run
unsigned DcAica_KeyOn(unsigned mask);       // returns the voices it took; the rest are for the mixer
void DcAica_KeyOff(unsigned mask);
void DcAica_Update(void);                   // envelopes, volume and pitch up to now
void DcAica_Decode(void);                   // audio thread: the rest of the samples key-ons started
int DcAica_StreamReverb(int on);            // sends the mixer's stream to the reverb; 0: cannot
void DcAica_RamWritten(unsigned addr, unsigned size);
void DcAica_Reset(void);

// For the overlay and the serial line, since the last DcAica_StatsClear.
typedef struct {
    unsigned playing, key_ons, software, decoded, decode_max_us, update_us, evicted;
} DcAicaStats;
extern DcAicaStats dc_aica_stats;

#endif
