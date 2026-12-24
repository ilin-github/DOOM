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
//	DOOM graphics stuff for X11, UNIX.
//	DOOM graphics, keyboard and mouse, using SDL2.
//
//-----------------------------------------------------------------------------

static const char
rcsid[] = "$Id: i_x.c,v 1.6 1997/02/03 22:45:10 b1 Exp $";

#include <stdlib.h>
#include <string.h>

#include <SDL.h>

#include "doomstat.h"
#include "i_system.h"
#include "i_video.h"
#include "v_video.h"
#include "m_argv.h"
#include "d_main.h"

#include "doomdef.h"

// The original frame buffer is 320x200, but was always displayed on a 4:3 screen,
//  so its pixels are taller than they are wide.
#define DISPLAYHEIGHT		(SCREENWIDTH*3/4)

// Enough for a 5K display.
#define MAXUPSCALE		4

static SDL_Window*	window;
static SDL_Renderer*	renderer;
static SDL_Texture*	texture;

// The picture enlarged by a whole number, NULL if not in use.
static SDL_Texture*	upscaled;
static int		upscale;

static Uint32		colors[256];

extern int		usemouse;

// Mouse state. Buttons use the bits of ev_mouse: 1 left, 2 right, 4 middle.
static boolean		nomouse;
static boolean		mousegrabbed;
static int		mousebuttonstate;


//
// xlatekey
// Translates an SDL key to a DOOM key, 0 if there is none.
//
static int xlatekey (SDL_Keysym* key)
{
    switch (key->sym)
    {
      case SDLK_LEFT:		return KEY_LEFTARROW;
      case SDLK_RIGHT:		return KEY_RIGHTARROW;
      case SDLK_DOWN:		return KEY_DOWNARROW;
      case SDLK_UP:		return KEY_UPARROW;
      case SDLK_ESCAPE:		return KEY_ESCAPE;
      case SDLK_KP_ENTER:
      case SDLK_RETURN:		return KEY_ENTER;
      case SDLK_TAB:		return KEY_TAB;
      case SDLK_F1:		return KEY_F1;
      case SDLK_F2:		return KEY_F2;
      case SDLK_F3:		return KEY_F3;
      case SDLK_F4:		return KEY_F4;
      case SDLK_F5:		return KEY_F5;
      case SDLK_F6:		return KEY_F6;
      case SDLK_F7:		return KEY_F7;
      case SDLK_F8:		return KEY_F8;
      case SDLK_F9:		return KEY_F9;
      case SDLK_F10:		return KEY_F10;
      case SDLK_F11:		return KEY_F11;
      case SDLK_F12:		return KEY_F12;
      case SDLK_DELETE:
      case SDLK_BACKSPACE:	return KEY_BACKSPACE;
      case SDLK_PAUSE:		return KEY_PAUSE;
      case SDLK_KP_EQUALS:
      case SDLK_KP_PLUS:
      case SDLK_EQUALS:		return KEY_EQUALS;
      case SDLK_KP_MINUS:
      case SDLK_MINUS:		return KEY_MINUS;
      case SDLK_LSHIFT:
      case SDLK_RSHIFT:		return KEY_RSHIFT;
      case SDLK_LCTRL:
      case SDLK_RCTRL:		return KEY_RCTRL;
      case SDLK_LALT:
      case SDLK_RALT:		return KEY_RALT;
    }

    if (key->sym >= ' ' && key->sym <= '~')
	return key->sym;

    // Keyboard layouts without latin letters: go by the key's position.
    if (key->scancode >= SDL_SCANCODE_A && key->scancode <= SDL_SCANCODE_Z)
	return 'a' + key->scancode - SDL_SCANCODE_A;

    return 0;
}


static int xlatebutton (int button)
{
    switch (button)
    {
      case SDL_BUTTON_LEFT:	return 1;
      case SDL_BUTTON_RIGHT:	return 2;
      case SDL_BUTTON_MIDDLE:	return 4;
    }
    return 0;
}


//
// UpdateMouseGrab
// Only hold on to the mouse while it is steering the player.
//
static void UpdateMouseGrab (void)
{
    boolean	grab;

    grab = !nomouse
	&& gamestate == GS_LEVEL
	&& !demoplayback
	&& !menuactive
	&& !paused
	&& (SDL_GetWindowFlags (window) & SDL_WINDOW_INPUT_FOCUS);

    if (grab == mousegrabbed)
	return;

    mousegrabbed = grab;
    SDL_SetRelativeMouseMode (grab ? SDL_TRUE : SDL_FALSE);

    // Drop the motion that was made before the switch.
    SDL_GetRelativeMouseState (NULL, NULL);
    SDL_FlushEvent (SDL_MOUSEMOTION);
}


void I_ShutdownGraphics (void)
{
    if (upscaled)
	SDL_DestroyTexture (upscaled);
    if (texture)
	SDL_DestroyTexture (texture);
    if (renderer)
	SDL_DestroyRenderer (renderer);
    if (window)
	SDL_DestroyWindow (window);

    upscaled = NULL;
    texture = NULL;
    renderer = NULL;
    window = NULL;

    SDL_QuitSubSystem (SDL_INIT_VIDEO);
}



//
// I_StartFrame
//
void I_StartFrame (void)
{
    // er?

}


//
// I_StartTic
//
void I_StartTic (void)
{
    static int	lastbuttons;

    SDL_Event	sdlevent;
    event_t	event;
    int		pressed;
    int		buttons;
    int		dx;
    int		dy;

    if (!window)
	return;

    UpdateMouseGrab ();

    pressed = dx = dy = 0;

    while (SDL_PollEvent (&sdlevent))
    {
	switch (sdlevent.type)
	{
	  case SDL_QUIT:
	    I_Quit ();
	    break;

	  case SDL_KEYDOWN:
	    // Leave the Command key shortcuts to the system.
	    if (sdlevent.key.keysym.mod & KMOD_GUI)
		break;
	    // Key repeat is only of use for the menu sliders.
	    if (sdlevent.key.repeat && !menuactive)
		break;
	    event.type = ev_keydown;
	    event.data1 = xlatekey (&sdlevent.key.keysym);
	    event.data2 = event.data3 = 0;
	    if (event.data1)
		D_PostEvent (&event);
	    break;

	  case SDL_KEYUP:
	    event.type = ev_keyup;
	    event.data1 = xlatekey (&sdlevent.key.keysym);
	    event.data2 = event.data3 = 0;
	    if (event.data1)
		D_PostEvent (&event);
	    break;

	  case SDL_MOUSEBUTTONDOWN:
	    pressed |= xlatebutton (sdlevent.button.button);
	    mousebuttonstate |= xlatebutton (sdlevent.button.button);
	    break;

	  case SDL_MOUSEBUTTONUP:
	    mousebuttonstate &= ~xlatebutton (sdlevent.button.button);
	    break;

	  case SDL_MOUSEMOTION:
	    if (mousegrabbed)
	    {
		dx += sdlevent.motion.xrel;
		dy += sdlevent.motion.yrel;
	    }
	    break;
	}
    }

    if (nomouse)
	return;

    // The game keeps only the last mouse event of a tic, so send a single one.
    // A click that was released already still has to be seen for one tic.
    buttons = mousebuttonstate | pressed;

    if (dx || dy || buttons != lastbuttons)
    {
	event.type = ev_mouse;
	event.data1 = buttons;
	event.data2 = dx << 2;
	event.data3 = -dy << 2;
	D_PostEvent (&event);
	lastbuttons = buttons;
    }
}


//
// I_UpdateNoBlit
//
void I_UpdateNoBlit (void)
{
    // what is this?
}

//
// UpdateUpscale
// The window is hardly ever a whole multiple of the frame buffer. Scaling
//  to it directly gives either pixels of uneven size or a blurred picture.
// So first enlarge to a multiple that covers the window, with sharp pixels,
//  and then smoothly shrink that to the size of the window.
//
static void UpdateUpscale (void)
{
    SDL_RendererInfo	info;
    int			width;
    int			height;
    int			scale;

    if (SDL_GetRendererOutputSize (renderer, &width, &height) < 0)
	return;

    // the part of the window that shows the picture
    if (width*DISPLAYHEIGHT > height*SCREENWIDTH)
	width = height*SCREENWIDTH/DISPLAYHEIGHT;
    else
	height = width*DISPLAYHEIGHT/SCREENWIDTH;

    scale = 1;
    while (scale < MAXUPSCALE
	   && (FRAMEWIDTH*scale < width || FRAMEHEIGHT*scale < height))
	scale++;

    if (SDL_GetRendererInfo (renderer, &info) == 0)
	while (scale > 1
	       && ((info.max_texture_width
		    && FRAMEWIDTH*scale > info.max_texture_width)
		   || (info.max_texture_height
		       && FRAMEHEIGHT*scale > info.max_texture_height)))
	    scale--;

    if (scale == upscale)
	return;
    upscale = scale;

    if (upscaled)
	SDL_DestroyTexture (upscaled);
    upscaled = NULL;

    // Without this texture the picture is only a bit less sharp.
    if (scale > 1 && SDL_RenderTargetSupported (renderer))
	upscaled = SDL_CreateTexture (renderer,
				      SDL_PIXELFORMAT_ARGB8888,
				      SDL_TEXTUREACCESS_TARGET,
				      FRAMEWIDTH*scale, FRAMEHEIGHT*scale);

    SDL_SetTextureScaleMode (texture, upscaled
			     ? SDL_ScaleModeNearest : SDL_ScaleModeLinear);
    if (upscaled)
	SDL_SetTextureScaleMode (upscaled, SDL_ScaleModeLinear);
}


//
// I_FinishUpdate
//
void I_FinishUpdate (void)
{
    static int	lasttic;
    static byte	white = 0xff;
    static byte	black = 0x0;
    int		tics;
    int		i;
    int		x;
    int		y;
    void*	pixels;
    int		pitch;
    byte*	src;
    Uint32*	dest;

    // draws little dots on the bottom of the screen
    if (devparm)
    {
	i = I_GetTime();
	tics = i - lasttic;
	lasttic = i;
	if (tics > 20) tics = 20;

	for (i=0 ; i<tics*2 ; i+=2)
	    V_DrawBlock (i, SCREENHEIGHT-1, 0, 1, 1, &white);
	for ( ; i<20*2 ; i+=2)
	    V_DrawBlock (i, SCREENHEIGHT-1, 0, 1, 1, &black);
    }

    if (SDL_LockTexture (texture, NULL, &pixels, &pitch) < 0)
	I_Error ("SDL_LockTexture: %s", SDL_GetError ());

    src = screens[0];
    for (y=0 ; y<FRAMEHEIGHT ; y++)
    {
	dest = (Uint32 *)((byte *)pixels + y*pitch);
	for (x=0 ; x<FRAMEWIDTH ; x++)
	    *dest++ = colors[*src++];
    }

    SDL_UnlockTexture (texture);

    UpdateUpscale ();

    if (upscaled)
    {
	SDL_SetRenderTarget (renderer, upscaled);
	SDL_RenderCopy (renderer, texture, NULL, NULL);
	SDL_SetRenderTarget (renderer, NULL);
    }

    SDL_RenderClear (renderer);
    SDL_RenderCopy (renderer, upscaled ? upscaled : texture, NULL, NULL);
    SDL_RenderPresent (renderer);
}


//
// I_ReadScreen
//
void I_ReadScreen (byte* scr)
{
    memcpy (scr, screens[0], FRAMEWIDTH*FRAMEHEIGHT);
}


//
// I_SetPalette
//
void I_SetPalette (byte* palette)
{
    int		i;
    Uint32	r;
    Uint32	g;
    Uint32	b;

    for (i=0 ; i<256 ; i++)
    {
	r = gammatable[usegamma][*palette++];
	g = gammatable[usegamma][*palette++];
	b = gammatable[usegamma][*palette++];
	colors[i] = 0xff000000 | (r<<16) | (g<<8) | b;
    }
}


void I_InitGraphics (void)
{
    static boolean	firsttime = true;
    int			multiply;
    Uint32		flags;

    if (!firsttime)
	return;
    firsttime = false;

    // Window size, in multiples of the original resolution.
    multiply = 3;
    if (M_CheckParm ("-1"))
	multiply = 1;
    if (M_CheckParm ("-2"))
	multiply = 2;
    if (M_CheckParm ("-3"))
	multiply = 3;
    if (M_CheckParm ("-4"))
	multiply = 4;

    nomouse = M_CheckParm ("-nomouse") || !usemouse;

    if (SDL_InitSubSystem (SDL_INIT_VIDEO) < 0)
	I_Error ("Could not initialize SDL video: %s", SDL_GetError ());

    flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    if (M_CheckParm ("-fullscreen"))
	flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;

    window = SDL_CreateWindow ("DOOM",
			       SDL_WINDOWPOS_CENTERED,
			       SDL_WINDOWPOS_CENTERED,
			       SCREENWIDTH*multiply,
			       DISPLAYHEIGHT*multiply,
			       flags);
    if (!window)
	I_Error ("Could not create window: %s", SDL_GetError ());

    renderer = SDL_CreateRenderer (window, -1, SDL_RENDERER_PRESENTVSYNC);
    if (!renderer)
	renderer = SDL_CreateRenderer (window, -1, 0);
    if (!renderer)
	I_Error ("Could not create renderer: %s", SDL_GetError ());

    // Letterbox instead of stretching when the window is not 4:3.
    SDL_RenderSetLogicalSize (renderer, SCREENWIDTH*4, DISPLAYHEIGHT*4);

    texture = SDL_CreateTexture (renderer,
				 SDL_PIXELFORMAT_ARGB8888,
				 SDL_TEXTUREACCESS_STREAMING,
				 FRAMEWIDTH, FRAMEHEIGHT);
    if (!texture)
	I_Error ("Could not create texture: %s", SDL_GetError ());
    SDL_SetTextureScaleMode (texture, SDL_ScaleModeLinear);
}
