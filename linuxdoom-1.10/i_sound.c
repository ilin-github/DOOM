// Emacs style mode select   -*- C++ -*- 
//-----------------------------------------------------------------------------
//
// $Id:$
//
// Copyright (C) 1993-1996 by id Software, Inc.
//
// This source is available for distribution and/or modification
// only under the terms of the DOOM Source Code License as
// published by id Software. All rights reserved.
//
// The source is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// FITNESS FOR A PARTICULAR PURPOSE. See the DOOM Source Code License
// for more details.
//
// $Log:$
//
// DESCRIPTION:
//	System interface for sound, using SDL2.
//
//-----------------------------------------------------------------------------

static const char
rcsid[] = "$Id: i_unix.c,v 1.5 1997/02/03 22:45:10 b1 Exp $";

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#include <SDL.h>

#include "z_zone.h"

#include "i_system.h"
#include "i_sound.h"
#include "m_argv.h"
#include "w_wad.h"

#include "doomdef.h"


// Output format: signed 16bit stereo.
#define SAMPLERATE		44100	// Hz
#define SAMPLECOUNT		1024	// per callback

// The number of internal mixing channels.
#define NUM_CHANNELS		16

// Sound lumps start with a format word, the sample rate,
//  and the number of 8bit samples.
#define SFXHEADERSIZE		8

typedef struct
{
    // Zero if the channel is free.
    int			handle;
    int			id;

    unsigned char*	data;
    unsigned int	length;

    // Current sample, 16.16 fraction and step per output sample.
    unsigned int	position;
    unsigned int	fraction;
    unsigned int	step;

    int			leftvol;
    int			rightvol;

} mixchannel_t;

// Shared with the audio thread, only touch with the device locked.
static mixchannel_t	mixchannels[NUM_CHANNELS];

static SDL_AudioDeviceID	audiodevice;

// Length and sample rate of all sound effects.
static int		lengths[NUMSFX];
static int		samplerates[NUMSFX];


//
// getsfx
// Loads the sound data from the WAD lump, for a single sound.
// Not every IWAD has every sound: those that are missing stay silent.
//
static void getsfx (int id)
{
    char		name[20];
    int			lump;
    int			size;
    int			length;
    unsigned char*	data;

    sprintf (name, "ds%s", S_sfx[id].name);
    lump = W_CheckNumForName (name);

    if (lump == -1)
	return;

    size = W_LumpLength (lump);
    if (size <= SFXHEADERSIZE)
	return;

    data = W_CacheLumpNum (lump, PU_STATIC);
    length = data[4] | (data[5]<<8) | (data[6]<<16) | (data[7]<<24);
    if (length < 0 || length > size - SFXHEADERSIZE)
	length = size - SFXHEADERSIZE;

    S_sfx[id].data = data + SFXHEADERSIZE;
    lengths[id] = length;
    samplerates[id] = data[2] | (data[3]<<8);
}


//
// SetChannelParams
//
static void
SetChannelParams
( mixchannel_t*	chan,
  int		vol,
  int		sep,
  int		pitch )
{
    double	rate;

    // Volume is 0-15, separation is 0 (left) to 255 (right).
    // Each side falls off with the square of the separation.
    sep += 1;
    chan->leftvol = vol*8 - ((vol*8*sep*sep) >> 16);
    sep -= 257;
    chan->rightvol = vol*8 - ((vol*8*sep*sep) >> 16);

    // A pitch of 128 is normal speed, 64 steps are an octave.
    rate = samplerates[chan->id] * pow (2.0, (pitch-128)/64.0);
    chan->step = (unsigned int)(rate/SAMPLERATE*65536.0);
}


//
// FindChannel
//
static mixchannel_t* FindChannel (int handle)
{
    int		i;

    if (handle > 0)
	for (i=0 ; i<NUM_CHANNELS ; i++)
	    if (mixchannels[i].handle == handle)
		return &mixchannels[i];

    return NULL;
}


static short Clamp (int sample)
{
    if (sample > 0x7fff)
	return 0x7fff;
    if (sample < -0x8000)
	return -0x8000;
    return sample;
}


//
// MixAudio
// Called on the audio thread whenever the device needs more samples.
//
static void MixAudio (void* unused, Uint8* stream, int len)
{
    short*		out = (short *)stream;
    int			count = len / (2*sizeof(short));
    int			i;
    int			left;
    int			right;
    int			sample;
    int			next;
    mixchannel_t*	chan;

    while (count--)
    {
	left = right = 0;

	for (i=0, chan=mixchannels ; i<NUM_CHANNELS ; i++, chan++)
	{
	    if (!chan->handle)
		continue;

	    // Interpolate between the unsigned 8bit samples.
	    sample = chan->data[chan->position] - 128;
	    next = chan->position+1 < chan->length
		? chan->data[chan->position+1] - 128 : 0;
	    sample = sample*256 + (((next-sample) * (int)chan->fraction) >> 8);

	    left += sample * chan->leftvol / 127;
	    right += sample * chan->rightvol / 127;

	    chan->fraction += chan->step;
	    chan->position += chan->fraction >> 16;
	    chan->fraction &= 0xffff;

	    if (chan->position >= chan->length)
		chan->handle = 0;
	}

	*out++ = Clamp (left);
	*out++ = Clamp (right);
    }
}


//
// SFX API
//
void I_SetChannels (void)
{
}


//
// Retrieve the raw data lump index
//  for a given SFX name.
//
int I_GetSfxLumpNum (sfxinfo_t* sfx)
{
    char	namebuf[9];

    sprintf (namebuf, "ds%s", sfx->name);
    return W_CheckNumForName (namebuf);
}


//
// I_StartSound
// Returns a handle, or zero if the sound can not be played.
//
int
I_StartSound
( int		id,
  int		vol,
  int		sep,
  int		pitch,
  int		priority )
{
    static int		lasthandle = 0;

    int			i;
    int			handle;
    mixchannel_t*	chan;

    if (!audiodevice || !S_sfx[id].data)
	return 0;

    SDL_LockAudioDevice (audiodevice);

    // Take a free channel, or the one that was started first.
    chan = &mixchannels[0];
    for (i=0 ; i<NUM_CHANNELS ; i++)
    {
	if (!mixchannels[i].handle)
	{
	    chan = &mixchannels[i];
	    break;
	}
	if (mixchannels[i].handle < chan->handle)
	    chan = &mixchannels[i];
    }

    handle = ++lasthandle;

    chan->handle = handle;
    chan->id = id;
    chan->data = S_sfx[id].data;
    chan->length = lengths[id];
    chan->position = 0;
    chan->fraction = 0;
    SetChannelParams (chan, vol, sep, pitch);

    SDL_UnlockAudioDevice (audiodevice);

    return handle;
}


void I_StopSound (int handle)
{
    mixchannel_t*	chan;

    if (!audiodevice)
	return;

    SDL_LockAudioDevice (audiodevice);
    chan = FindChannel (handle);
    if (chan)
	chan->handle = 0;
    SDL_UnlockAudioDevice (audiodevice);
}


int I_SoundIsPlaying (int handle)
{
    int		playing;

    if (!audiodevice)
	return 0;

    SDL_LockAudioDevice (audiodevice);
    playing = FindChannel (handle) != NULL;
    SDL_UnlockAudioDevice (audiodevice);

    return playing;
}


void
I_UpdateSoundParams
( int		handle,
  int		vol,
  int		sep,
  int		pitch )
{
    mixchannel_t*	chan;

    if (!audiodevice)
	return;

    SDL_LockAudioDevice (audiodevice);
    chan = FindChannel (handle);
    if (chan)
	SetChannelParams (chan, vol, sep, pitch);
    SDL_UnlockAudioDevice (audiodevice);
}


//
// Mixing is done on the audio thread,
//  there is nothing to do in the game loop.
//
void I_UpdateSound (void)
{
}

void I_SubmitSound (void)
{
}


void I_ShutdownSound (void)
{
    if (!audiodevice)
	return;

    SDL_CloseAudioDevice (audiodevice);
    audiodevice = 0;
    SDL_QuitSubSystem (SDL_INIT_AUDIO);
}


void I_InitSound (void)
{
    SDL_AudioSpec	want;
    int			i;

    if (M_CheckParm ("-nosound"))
	return;

    // Load all sounds at start, keep static.
    for (i=1 ; i<NUMSFX ; i++)
	if (!S_sfx[i].link)
	    getsfx (i);

    // Aliases, like the chaingun sound that is linked to the pistol.
    for (i=1 ; i<NUMSFX ; i++)
	if (S_sfx[i].link)
	{
	    S_sfx[i].data = S_sfx[i].link->data;
	    lengths[i] = lengths[S_sfx[i].link - S_sfx];
	    samplerates[i] = samplerates[S_sfx[i].link - S_sfx];
	}

    // The game is playable without sound, so carry on if there is no device.
    if (SDL_InitSubSystem (SDL_INIT_AUDIO) < 0)
    {
	fprintf (stderr, "I_InitSound: %s\n", SDL_GetError ());
	return;
    }

    SDL_zero (want);
    want.freq = SAMPLERATE;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = SAMPLECOUNT;
    want.callback = MixAudio;

    audiodevice = SDL_OpenAudioDevice (NULL, 0, &want, NULL, 0);
    if (!audiodevice)
    {
	fprintf (stderr, "I_InitSound: %s\n", SDL_GetError ());
	SDL_QuitSubSystem (SDL_INIT_AUDIO);
	return;
    }

    SDL_PauseAudioDevice (audiodevice, 0);
    fprintf (stderr, "I_InitSound: sound module ready\n");
}


//
// MUSIC API.
// Still no music done.
// Remains. Dummies.
//
void I_InitMusic (void)			{ }
void I_ShutdownMusic (void)		{ }

void I_SetMusicVolume (int volume)
{
    snd_MusicVolume = volume;
}

void I_PlaySong (int handle, int looping)	{ }
void I_PauseSong (int handle)		{ }
void I_ResumeSong (int handle)		{ }
void I_StopSong (int handle)		{ }
void I_UnRegisterSong (int handle)	{ }

int I_RegisterSong (void* data)
{
    return 1;
}
