/*
 * speech.h - E.V.E., the ship's voice: which file each of her sentences is, by
 * the number that the game knows it by, and its words for the display.
 *
 * The original has them all in its own data (300 of 36 bytes at 0x505C20;
 * 0x454730 says one). Here are the numbers that our own code uses, with words
 * of ours; when HELLBEND.EXE lies beside the game's archives, its words are
 * read from there, for what she says of an objective too.
 */
#ifndef OHB_SPEECH_H
#define OHB_SPEECH_H

#include <stddef.h>
#include <stdint.h>

enum { OHB_SENTENCES = 300 };
typedef struct { char file[16], words[232]; } OhbSentence;   /* empty for none */
typedef struct { OhbSentence sentence[OHB_SENTENCES]; int from_game; } OhbSpeech;

void ohb_speech_begin(OhbSpeech *s);
int  ohb_speech_read(OhbSpeech *s, const uint8_t *exe, size_t size);   /* adds what is in the retail HELLBEND.EXE; 0 when it is another file */
/* The sentence that is this file ("fusn-des.wav"), or NULL. */
const OhbSentence *ohb_speech_of(const OhbSpeech *s, const char *file);
/* How long its words are to be read, in seconds. */
float ohb_speech_seconds(const char *words);

#endif
