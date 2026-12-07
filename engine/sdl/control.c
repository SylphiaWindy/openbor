/*
 * OpenBOR - http://www.chronocrash.com
 * -----------------------------------------------------------------------
 * All rights reserved, see LICENSE in OpenBOR root for details.
 *
 * Copyright (c) 2004 - 2014 OpenBOR Team
 */

// Generic control stuff (keyboard+joystick)

#include "video.h"
#include "globals.h"
#include "control.h"
#include "stristr.h"
#include "sblaster.h"
#include "joysticks.h"
#include "openbor.h"

#define T_AXIS 7000

#ifdef ANDROID
#include "jniutils.h"
#endif

#ifdef __SWITCH__
#include <switch.h>
#endif

SDL_Joystick *joystick[JOY_LIST_TOTAL];         // SDL struct for joysticks
SDL_Haptic *joystick_haptic[JOY_LIST_TOTAL];   // SDL haptic for joysticks
#if SDL2 && !defined(__SWITCH__)
// The same devices opened through SDL's game controller API, which knows
// which physical button is which on a pad and where its sticks are. The
// joystick handles above see only numbered buttons and axes.
static SDL_GameController *gamepad[JOY_LIST_TOTAL];
#endif
static int usejoy;						        // To be or Not to be used?
static int numjoy;						        // Number of Joy(s) found
static int lastkey;						        // Last keyboard key Pressed
static int lastjoy;                             // Last joystick button/axis/hat input

int sdl_game_started  = 0;

extern int default_keys[MAX_BTN_NUM];
extern s_playercontrols default_control;

#ifdef ANDROID
extern int nativeWidth;
extern int nativeHeight;
static TouchStatus touch_info;
#endif

/*
Here is where we aquiring all joystick events
and map them to BOR's layout.  Currently support
up to 4 controllers.
*/
void getPads(Uint8* keystate, Uint8* keystate_def)
{
	int i, j, x, axis;
	SDL_Event ev;
	while(SDL_PollEvent(&ev))
	{
		switch(ev.type)
		{
			case SDL_KEYDOWN:
#ifdef SDL2
				lastkey = ev.key.keysym.scancode;
				if((keystate[SDL_SCANCODE_LALT] || keystate[SDL_SCANCODE_RALT]) && (lastkey == SDL_SCANCODE_RETURN))
				{
					video_fullscreen_flip();
					keystate[SDL_SCANCODE_RETURN] = 0;
				}
				if(lastkey != SDL_SCANCODE_F10) break;
#else
				lastkey = ev.key.keysym.sym;
				if((keystate[SDLK_LALT] || keystate[SDLK_RALT]) && (lastkey == SDLK_RETURN))
				{
					video_fullscreen_flip();
					keystate[SDLK_RETURN] = 0;
				}
				if(lastkey != SDLK_F10) break;
#endif
#ifdef ANDROID
			case SDL_FINGERDOWN:
			{
				for(i=0; i<MAX_POINTERS; i++)
				{
					if(touch_info.pstatus[i] == TOUCH_STATUS_UP)
					{
						touch_info.pid[i] = ev.tfinger.fingerId;
						touch_info.px[i] = ev.tfinger.x*nativeWidth;
						touch_info.py[i] = ev.tfinger.y*nativeHeight;
						touch_info.pstatus[i] = TOUCH_STATUS_DOWN;

            // migration for White Dragon's vibration logic from SDLActivity.java
            if (is_touchpad_vibration_enabled() &&
                is_touch_area(touch_info.px[i], touch_info.py[i]))
            {
              jniutils_vibrate_device();
            }

						break;
					}
				}
				control_update_android_touch(&touch_info, MAX_POINTERS, keystate, keystate_def);
			}
				break;
			case SDL_FINGERUP:
			{
				for(i=0; i<MAX_POINTERS; i++)
				{
					if(touch_info.pid[i] == ev.tfinger.fingerId)
					{
						touch_info.pstatus[i] = TOUCH_STATUS_UP;
						break;
					}
				}
				control_update_android_touch(&touch_info, MAX_POINTERS, keystate, keystate_def);
			}
				break;
			case SDL_FINGERMOTION:
			{
				for(i=0; i<MAX_POINTERS; i++)
				{
					if(touch_info.pid[i] == ev.tfinger.fingerId)
					{
						touch_info.px[i] = ev.tfinger.x*nativeWidth;
						touch_info.py[i] = ev.tfinger.y*nativeHeight;
						touch_info.pstatus[i] = TOUCH_STATUS_DOWN;
						break;
					}
				}
				control_update_android_touch(&touch_info, MAX_POINTERS, keystate, keystate_def);
			}
				break;
#endif
#if 0
			// sdl 1.3 pause hack
			// we don't need it in sdl 2.0 in theory
			case SDL_WINDOWEVENT:
				if(ev.window.event==SDL_WINDOWEVENT_MINIMIZED)
				{
					//SDL_PauseAudio(1);
					SDL_PauseAudioDevice(audio_dev, 1);
					while(true)
					{
						if(SDL_PollEvent(&ev))
						{
							if(ev.type==SDL_WINDOWEVENT && ev.window.event==SDL_WINDOWEVENT_RESTORED)
							{
								//SDL_PauseAudio(0);
								SDL_PauseAudioDevice(audio_dev, 0);
								extern s_videomodes videomodes;
								video_set_mode(videomodes);
								//extern SDL_Surface* getSDLScreen();
								//SDL_Surface* s = getSDLScreen();
								//printf("screen %d %d   %d %d\n", s->w, s->h, videomodes.hRes, videomodes.vRes);
								break;
							}
						}
						SDL_Delay(1);
					}
				}
				break;
#endif
			case SDL_QUIT:
				borShutdown(0, DEFAULT_SHUTDOWN_MESSAGE);
				break;

			case SDL_JOYBUTTONUP:
				for(i=0; i<JOY_LIST_TOTAL; i++)
				{
					if(ev.jbutton.which == i)
					{
						if(joysticks[i].Type == JOY_TYPE_GAMEPARK)
						{
							if(ev.jbutton.button == 0 || ev.jbutton.button == 7 || ev.jbutton.button == 1) joysticks[i].Hats &= ~(JoystickBits[1]);
							if(ev.jbutton.button == 6 || ev.jbutton.button == 5 || ev.jbutton.button == 7) joysticks[i].Hats &= ~(JoystickBits[2]);
							if(ev.jbutton.button == 4 || ev.jbutton.button == 3 || ev.jbutton.button == 5) joysticks[i].Hats &= ~(JoystickBits[3]);
							if(ev.jbutton.button == 2 || ev.jbutton.button == 1 || ev.jbutton.button == 3) joysticks[i].Hats &= ~(JoystickBits[4]);
							if(ev.jbutton.button >= 8 && ev.jbutton.button <= 18) joysticks[i].Buttons &= ~(JoystickBits[ev.jbutton.button - 3]);
						}
						/*else
                        {
                            // add key flag from event
                            #ifdef ANDROID
                            joysticks[i].Buttons &= 0x00 << ev.jbutton.button;
                            #endif
                        }*/
					}
				}
				break;

			case SDL_JOYBUTTONDOWN:
				for(i=0; i<JOY_LIST_TOTAL; i++)
				{
					if (SDL_JoystickInstanceID(joystick[i]) == ev.jbutton.which)
					{
						//printf("Button down: controller %i, button %i\n", i, ev.jbutton.button);
						lastjoy = 1 + i * JOY_MAX_INPUTS + ev.jbutton.button;

						// add key flag from event
						/*#ifdef ANDROID
						joysticks[i].Buttons |= 0x01 << ev.jbutton.button;
						#endif*/
					}
				}
				break;

			case SDL_JOYHATMOTION:
				for(i=0; i<JOY_LIST_TOTAL; i++)
				{
					if (SDL_JoystickInstanceID(joystick[i]) == ev.jhat.which)
					{
						int hatfirst = 1 + i * JOY_MAX_INPUTS + joysticks[i].NumButtons + 2*joysticks[i].NumAxes + 4*ev.jhat.hat;
						x = (joysticks[i].Hats >> (4*ev.jhat.hat)) & 0x0F; // hat's previous state
						if(ev.jhat.value & SDL_HAT_UP       && !(x & SDL_HAT_UP))       lastjoy = hatfirst;
						if(ev.jhat.value & SDL_HAT_RIGHT    && !(x & SDL_HAT_RIGHT))	lastjoy = hatfirst + 1;
						if(ev.jhat.value & SDL_HAT_DOWN     && !(x & SDL_HAT_DOWN))	    lastjoy = hatfirst + 2;
						if(ev.jhat.value & SDL_HAT_LEFT     && !(x & SDL_HAT_LEFT))	    lastjoy = hatfirst + 3;
						//if(lastjoy) fprintf(stderr, "SDL_JOYHATMOTION - Joystick %i Hat %i (Index %i)\n", i, ev.jhat.hat, lastjoy);

						// add key flag from event (0x01 0x02 0x04 0x08)
						#ifdef ANDROID
						if(ev.jhat.value & SDL_HAT_UP)      joysticks[i].Hats |= SDL_HAT_UP         << (ev.jhat.hat*4);
						if(ev.jhat.value & SDL_HAT_RIGHT)   joysticks[i].Hats |= SDL_HAT_RIGHT      << (ev.jhat.hat*4);
						if(ev.jhat.value & SDL_HAT_DOWN)    joysticks[i].Hats |= SDL_HAT_DOWN       << (ev.jhat.hat*4);
						if(ev.jhat.value & SDL_HAT_LEFT)    joysticks[i].Hats |= SDL_HAT_LEFT       << (ev.jhat.hat*4);
						#endif
					}
				}
				break;
#ifndef __SWITCH__
			case SDL_JOYAXISMOTION:
				for(i=0; i<JOY_LIST_TOTAL; i++)
				{
					if (SDL_JoystickInstanceID(joystick[i]) == ev.jaxis.which)
					{
						int axisfirst = 1 + i * JOY_MAX_INPUTS + joysticks[i].NumButtons + 2*ev.jaxis.axis;
						x = (joysticks[i].Axes >> (2*ev.jaxis.axis)) & 0x03; // previous state of axis
						if(ev.jaxis.value <  -1*T_AXIS && !(x & 0x01))		lastjoy = axisfirst;
						if(ev.jaxis.value >     T_AXIS && !(x & 0x02))		lastjoy = axisfirst + 1;
						//if(lastjoy) fprintf(stderr, "SDL_JOYAXISMOTION - Joystick %i Axis %i = Position %i (Index %i)\n", i, ev.jaxis.axis, ev.jaxis.value, lastjoy);

						// add key flag from event
						#ifdef ANDROID
                        if(ev.jaxis.value < -1*T_AXIS)  { joysticks[i].Axes |= 0x01 << (ev.jaxis.axis*2); }
                        if(ev.jaxis.value >    T_AXIS)  { joysticks[i].Axes |= 0x02 << (ev.jaxis.axis*2); }
                        #endif
					}
				}
				break;

#endif
            // PLUG AND PLAY
            case SDL_JOYDEVICEADDED:
                if (ev.jdevice.which < JOY_LIST_TOTAL)
                {
                    int i = ev.jdevice.which;
                    char buffer[MAX_BUFFER_LEN];
                    char joy_name[MAX_BUFFER_LEN];
                    open_joystick(i);
                    //get_time_string(buffer, MAX_BUFFER_LEN, (time_t)ev.jdevice.timestamp, TIMESTAMP_PATTERN);
                    get_now_string(buffer, MAX_BUFFER_LEN, TIMESTAMP_PATTERN);
                    numjoy = SDL_NumJoysticks();
                    strcpy(joy_name,get_joystick_name(joysticks[i].Name));
                    printf("Joystick: \"%s\" connected at port: %d at %s\n",joy_name,i,buffer);
                }
                break;

            case SDL_JOYDEVICEREMOVED:
                if (ev.jdevice.which < JOY_LIST_TOTAL)
                {
                    int i = ev.jdevice.which;
                    if(joystick[i])
                    {
                        char buffer[MAX_BUFFER_LEN];
                        char joy_name[MAX_BUFFER_LEN];
                        get_now_string(buffer, MAX_BUFFER_LEN, TIMESTAMP_PATTERN);
                        //close_joystick(i); //Kratus (20-04-21) disable the entire code to maintain joystick IDs
                        numjoy = SDL_NumJoysticks();
                        strcpy(joy_name,get_joystick_name(joysticks[i].Name));
                        printf("Joystick: \"%s\" disconnected from port: %d at %s\n",joy_name,i,buffer);
                    }
                }
                break;

            default:
                break;
		}

	}

	if(joysticks[0].Type != JOY_TYPE_GAMEPARK)
	{
		// new PC joystick code - forget about SDL joystick events, just do a state check
		SDL_JoystickUpdate();
		for(i = 0; i < JOY_LIST_TOTAL; i++)
		{
			// reset state
			joysticks[i].Axes = joysticks[i].Hats = joysticks[i].Buttons = 0;
			if (joystick[i] == NULL) continue;

			// check buttons
			for(j = 0; j < joysticks[i].NumButtons; j++)
            {
#ifdef __SWITCH__
                // we want "plus" or "minus" button to send start in single joycon mode
                if(j == 10 || j == 11)
                {
                    joysticks[i].Buttons |= SDL_JoystickGetButton(joystick[i], j) << 10;
                    continue;
                }
                // Buttons is a u32, so anything past bit 31 has nowhere to go
                // and shifting there is undefined. This is what the old skip of
                // the "plus and minus" combo key at 34 was really guarding.
                else if(j >= 32)
                {
                    continue;
                }
#endif
                joysticks[i].Buttons |= SDL_JoystickGetButton(joystick[i], j) << j;
            }

#ifdef __SWITCH__
			/*
			 * SDL reports the d-pad and the left stick's four directions as
			 * separate buttons: 12-15 for the d-pad, 16-19 for the stick, in
			 * the same left, up, right, down order. control_switch.h binds
			 * movement to the stick, and OpenBOR binds one input per action,
			 * so fold the d-pad onto the same four bits to let either one
			 * drive movement.
			 *
			 * Older SDL merged the two itself, which is why the port did not
			 * need this originally.
			 *
			 * Not in single joycon mode: a sideways joycon turns the d-pad a
			 * quarter turn, and SDL has already turned the stick to match, so
			 * folding one onto the other would cross them.
			 */
			if(!savedata.single_joycon_mode)
			{
				joysticks[i].Buttons |= ((joysticks[i].Buttons >> 12) & 0x0F) << 16;
			}
#endif

			// check axes
			for(j = 0; j < joysticks[i].NumAxes; j++)
			{
				axis = SDL_JoystickGetAxis(joystick[i], j);
				if(axis < -1*T_AXIS)  { joysticks[i].Axes |= 0x01 << (j*2); }
				if(axis >    T_AXIS)  { joysticks[i].Axes |= 0x02 << (j*2); }
			}

			// check hats
			for(j = 0; j < joysticks[i].NumHats; j++)
            {
                //joysticks[i].Hats |= SDL_JoystickGetHat(joystick[i], j) << (j*4);

                Uint8 hat_value = SDL_JoystickGetHat(joystick[i], j);
                if(hat_value & SDL_HAT_UP)      joysticks[i].Hats |= SDL_HAT_UP     << (j*4);
                if(hat_value & SDL_HAT_RIGHT)   joysticks[i].Hats |= SDL_HAT_RIGHT  << (j*4);
                if(hat_value & SDL_HAT_DOWN)    joysticks[i].Hats |= SDL_HAT_DOWN   << (j*4);
                if(hat_value & SDL_HAT_LEFT)    joysticks[i].Hats |= SDL_HAT_LEFT   << (j*4);
            }

#ifdef __SWITCH__
			/*
			 * And the analog stick, which SDL reports twice: as the digital
			 * buttons 16-19 folded onto above, and as axes 0 and 1. libnx and
			 * SDL pick their own thresholds, so take either as movement.
			 *
			 * Axis bits run negative, positive per axis: 0 and 1 are the X
			 * axis, left and right; 2 and 3 the Y axis, up and down.
			 */
			if(joysticks[i].NumAxes >= 2)
			{
				if(joysticks[i].Axes & 0x01) joysticks[i].Buttons |= 1 << 16; // left
				if(joysticks[i].Axes & 0x04) joysticks[i].Buttons |= 1 << 17; // up
				if(joysticks[i].Axes & 0x02) joysticks[i].Buttons |= 1 << 18; // right
				if(joysticks[i].Axes & 0x08) joysticks[i].Buttons |= 1 << 19; // down
			}
#endif

			// combine axis, hat, and button state into a single value
			joysticks[i].Data = joysticks[i].Buttons;
			joysticks[i].Data |= joysticks[i].Axes << joysticks[i].NumButtons;
			joysticks[i].Data |= joysticks[i].Hats << (joysticks[i].NumButtons + 2*joysticks[i].NumAxes);
		}
	}

}

/*
Convert binary masked data to indexes
*/
static int flag_to_index(u64 flag)
{
	int index = 0;
	u64 bit = 1;
	while(!((bit<<index)&flag) && index<JOY_MAX_INPUTS-1) ++index;
	return index;
}

char* get_joystick_name(const char* name)
{
    char lname[strlen(name)];

    if (strlen(name) <= 0) return JOY_UNKNOWN_NAME;
    strcpy(lname,name);
    for(int i = 0; lname[i]; i++)
    {
        lname[i] = tolower(lname[i]);
    }
    if ( strstr(lname, "null") == NULL ) return JOY_UNKNOWN_NAME;
    return ( (char*)name );
}

/*
Search for usb joysticks. Set
types, defaults and keynames.
*/
void joystick_scan(int scan)
{
	//Kratus (20-04-21) new joystick scan, avoid accelerometer detection as buttons in Android
	int i;
	int numjoyNoAcc = 0;

	if(!scan) return;

	numjoy = SDL_NumJoysticks();
	numjoyNoAcc = numjoy;

	if (scan != 2)
    {
        for(i = 0; i < numjoy; i++)
        {
            char real_joy_name[MAX_BUFFER_LEN];

            strcpy(real_joy_name,SDL_JoystickNameForIndex(i));
            if (strcmp(real_joy_name, "Android Accelerometer") == 0)
            {
                --numjoyNoAcc;
            }
        }
        if(numjoyNoAcc <= 0)
        {
            printf("No Joystick(s) Found!\n");
            return;
        }
        else
        {
            printf("\n%d joystick(s) found!\n", numjoyNoAcc);
        }
    }

	if (numjoyNoAcc > JOY_LIST_TOTAL) numjoy = JOY_LIST_TOTAL; // avoid overflow bug

	for(i = 0; i < numjoy; i++)
	{
	    int joy_idx = i;
        char real_joy_name[MAX_BUFFER_LEN];

        strcpy(real_joy_name,SDL_JoystickNameForIndex(i));

        if (strcmp(real_joy_name, "Android Accelerometer") == 0)
        {
            continue;
        }

        open_joystick(joy_idx);

        if(scan != 2)
        {
            int is_rumble_support = (joystick_haptic[i] != NULL && SDL_HapticRumbleSupported(joystick_haptic[i])) ? 1 : 0;
            char* rumble_support = (is_rumble_support) ? "yes" : "no";

            // print JOY_MAX_INPUTS (64) spaces for alignment
            if(numjoy == 1)
            {
                printf("%s (%s) - %d axes, %d buttons, %d hat(s), rumble support: %s\n",
                        get_joystick_name(joysticks[joy_idx].Name), SDL_JoystickName(i), joysticks[joy_idx].NumAxes, joysticks[joy_idx].NumButtons, joysticks[joy_idx].NumHats, rumble_support);
            }
            else if(numjoy > 1)
            {
                if(joy_idx) printf("\n");
                printf("%d. %s (%s) - %d axes, %d buttons, %d hat(s), rumble support: %s\n", i + 1,
                        get_joystick_name(joysticks[joy_idx].Name), SDL_JoystickName(i), joysticks[joy_idx].NumAxes, joysticks[joy_idx].NumButtons, joysticks[joy_idx].NumHats, rumble_support);
            }
        }
	}
}

/*
Open a single joystick
*/
void open_joystick(int i)
{
    int j;

    if ( ( joystick[i] = SDL_JoystickOpen(i) ) == NULL )
    {
       printf("\nWarning: Unable to initialize joystick in port: %d! SDL Error: %s\n", i, SDL_GetError());
       return;
    }
    joysticks[i].NumHats = SDL_JoystickNumHats(joystick[i]);
    joysticks[i].NumAxes = SDL_JoystickNumAxes(joystick[i]);
    joysticks[i].NumButtons = SDL_JoystickNumButtons(joystick[i]);

    strcpy(joysticks[i].Name, SDL_JoystickName(i));

    joystick_haptic[i] = SDL_HapticOpenFromJoystick(joystick[i]);
    if (joystick_haptic[i] != NULL)
    {
        //Get initialize rumble
        if( SDL_HapticRumbleInit( joystick_haptic[i] ) < 0 )
        {
            printf("\nWarning: Unable to initialize rumble for joystick: %s in port: %d! SDL Error: %s\n", joysticks[i].Name, i, SDL_GetError());
        }
    }

#if SDL2 && !defined(__SWITCH__)
    if(SDL_IsGameController(i))
    {
        gamepad[i] = SDL_GameControllerOpen(i);
        if(gamepad[i]) printf("Game pad layout known for port %d, playing it alongside the bindings.\n", i);
    }
#endif

    #if GP2X
    joysticks[i].Type = JOY_TYPE_GAMEPARK;
    for(j = 0; j < JOY_MAX_INPUTS + 1; j++)
    {
        if(j) joysticks[i].KeyName[j] = GameparkKeyName[j + i * JOY_MAX_INPUTS];
        else joysticks[i].KeyName[j] = GameparkKeyName[j];
    }
    #else
    //SDL_JoystickEventState(SDL_IGNORE); // disable joystick events
    for(j = 1; j < JOY_MAX_INPUTS + 1; j++)
    {
        strcpy(joysticks[i].KeyName[j], PC_GetJoystickKeyName(i, j));
    }
    #endif

    return;
}

void reset_joystick_map(int i)
{
	memset(joysticks[i].Name,0,sizeof(joysticks[i].Name));
	memset(joysticks[i].KeyName,0,sizeof(joysticks[i].KeyName));
	joysticks[i].Type = 0;
	joysticks[i].NumHats = 0;
	joysticks[i].NumAxes = 0;
	joysticks[i].NumButtons = 0;
	joysticks[i].Hats = 0;
	joysticks[i].Axes = 0;
	joysticks[i].Buttons = 0;
	joysticks[i].Data = 0;
    set_default_joystick_keynames(i);
}

/*
Reset All data back to Zero and
destroy all SDL Joystick data.
*/
void control_exit()
{
	int i;
	for(i = 0; i < numjoy; i++)
    {
		close_joystick(i);
	}
	usejoy = 0;
}

/*
Reset single joystick
*/
void close_joystick(int i)
{
	if(joystick[i] != NULL) SDL_JoystickClose(joystick[i]);
	if(joystick_haptic[i] != NULL) SDL_HapticClose(joystick_haptic[i]);
#if SDL2 && !defined(__SWITCH__)
	if(gamepad[i] != NULL) SDL_GameControllerClose(gamepad[i]);
	gamepad[i] = NULL;
#endif
	joystick[i] = NULL;
	joystick_haptic[i] = NULL;
	reset_joystick_map(i);
}

/*
Create default values for joysticks if enabled.
Then scan for joysticks and update their data.
*/
void control_init(int joy_enable)
{
	int i;

#ifdef GP2X
	usejoy = joy_enable ? joy_enable : 1;
#else
	usejoy = joy_enable;
#endif

#ifdef __SWITCH__
	if(savedata.single_joycon_mode)
		SDL_SetHint("SDL_HINT_SINGLE_JOYCONS_MODE", "1");
	else
		SDL_SetHint("SDL_HINT_SINGLE_JOYCONS_MODE", "0");
#endif

	//memset(joysticks, 0, sizeof(s_joysticks) * JOY_LIST_TOTAL);
	for(i = 0; i < JOY_LIST_TOTAL; i++)
	{
        joystick[i] = NULL;
        joystick_haptic[i] = NULL;
#if SDL2 && !defined(__SWITCH__)
        gamepad[i] = NULL;
#endif
		reset_joystick_map(i);
	}
	joystick_scan(usejoy);

#ifdef ANDROID
	for(i = 0; i < MAX_POINTERS; i++)
    {
        touch_info.pstatus[i] = TOUCH_STATUS_UP;
    }
#endif
}

void set_default_joystick_keynames(int i)
{
    int j;
    for(j = 0; j < JOY_MAX_INPUTS + 1; j++)
    {
        if(j) strcpy(joysticks[i].KeyName[j], "DISCONNECTED"); //Kratus (20-04-21) rename all keys when disconnected
		// if(j) strcpy(joysticks[i].KeyName[j], JoystickKeyName[j + i * JOY_MAX_INPUTS]);
        // else  strcpy(joysticks[i].KeyName[j], JoystickKeyName[j]);
    }
}

char *control_getkeyname(unsigned int keycode)
{
	int i;
	for(i = 0; i < JOY_LIST_TOTAL; i++)
	{
		if((keycode >= (JOY_LIST_FIRST + 1 + (i * JOY_MAX_INPUTS))) && (keycode <= JOY_LIST_FIRST + JOY_MAX_INPUTS + (i * JOY_MAX_INPUTS)))
			return (char*)joysticks[i].KeyName[keycode - (JOY_LIST_FIRST + (i * JOY_MAX_INPUTS))];
	}

	if(keycode > SDLK_FIRST && keycode < SDLK_LAST)
		return JOY_GetKeyName(keycode);
	else
	if(keycode == CONTROL_NONE) //Kratus (20-04-21) value used to clear all keys
		return "NONE";
	else
		return "...";
}

/*
Set global variable, which is used for
enabling and disabling all joysticks.
*/
int control_usejoy(int enable)
{
	usejoy = enable;
	return 0;
}

#if ANDROID
/*
Get if touchscreen vibration is active
*/
int is_touchpad_vibration_enabled()
{
	return savedata.is_touchpad_vibration_enabled;
}
#endif

/*
Only used in openbor.c to get current status
of joystick usage.
*/
int control_getjoyenabled()
{
	return usejoy;
}


void control_setkey(s_playercontrols * pcontrols, unsigned int flag, int key)
{
	if(!pcontrols) return;
	pcontrols->settings[flag_to_index(flag)] = key;
	pcontrols->keyflags = pcontrols->newkeyflags = 0;
}

#if ANDROID
/*
Android touch logic, the rest of the code is in android/jni/video.c,
maybe they'll be merged someday.
*/
extern float bx[MAXTOUCHB];
extern float by[MAXTOUCHB];
extern float br[MAXTOUCHB];
extern unsigned touchstates[MAXTOUCHB];
int hide_t = 5000;
void control_update_android_touch(TouchStatus *touch_info, int maxp, Uint8* keystate, Uint8* keystate_def)
{
	int i, j;
	float tx, ty, tr;
	float r[MAXTOUCHB];
	float dirx, diry, circlea, circleb, tan;

	memset(touchstates, 0, sizeof(touchstates));

	for(j=0; j<MAXTOUCHB; j++)
	{
		r[j] = br[j]*br[j]*(1.5*1.5);
	}
	dirx = (bx[SDID_MOVERIGHT]+bx[SDID_MOVELEFT])/2.0;
	diry = (by[SDID_MOVEUP]+by[SDID_MOVEDOWN])/2.0;
	circlea = bx[SDID_MOVERIGHT]-dirx-br[SDID_MOVEUP];
	circleb = bx[SDID_MOVERIGHT]-dirx+br[SDID_MOVEUP]*1.5;
	circlea *= circlea;
	circleb *= circleb;
	#define tana 0.577350f
	#define tanb 1.732051f
	for (i=0; i<maxp; i++)
	{
		if(touch_info->pstatus[i] == TOUCH_STATUS_UP) continue;
		tx = touch_info->px[i]-dirx;
		ty = touch_info->py[i]-diry;
		tr = tx*tx + ty*ty;
		//direction button logic is different, check a ring instead of individual buttons
		if(tr>circlea && tr<=circleb)
		{
			if(tx<0)
			{
				tan = ty/tx;
				if(tan>=-tana && tan<=tana)
                {
					touchstates[SDID_MOVELEFT] = 1;
				}
				else if(tan<-tanb)
                {
					touchstates[SDID_MOVEDOWN] = 1;
				}
				else if(tan>tanb)
				{
					touchstates[SDID_MOVEUP] = 1;
				}
				else if(ty<0)
				{
					touchstates[SDID_MOVEUP] = touchstates[SDID_MOVELEFT] = 1;
				}
				else
				{
					touchstates[SDID_MOVELEFT] = touchstates[SDID_MOVEDOWN] = 1;
                }
			}
			else if(tx>0)
			{
				tan = ty/tx;
				if(tan>=-tana && tan<=tana)
                {
					touchstates[SDID_MOVERIGHT] = 1;
				}
				else if(tan<-tanb)
				{
					touchstates[SDID_MOVEUP] = 1;
				}
				else if(tan>tanb)
                {
					touchstates[SDID_MOVEDOWN] = 1;
				}
				else if(ty<0)
                {
					touchstates[SDID_MOVEUP] = touchstates[SDID_MOVERIGHT] = 1;
				}
				else
                {
					touchstates[SDID_MOVERIGHT] = touchstates[SDID_MOVEDOWN] = 1;
                }
			}
			else
			{
				if(ty>0)
				{
                    touchstates[SDID_MOVEDOWN] = 1;
				}
				else
				{
				    touchstates[SDID_MOVEUP] = 1;
                }
			}
		}
		//rest buttons
		for(j=0; j<MAXTOUCHB; j++)
		{
			if(j==SDID_MOVERIGHT || j==SDID_MOVEUP ||
				j==SDID_MOVELEFT || j==SDID_MOVEDOWN)
				continue;
			tx = touch_info->px[i]-bx[j];
			ty = touch_info->py[i]-by[j];
			tr = tx*tx + ty*ty;
			if(tr<=r[j])
            {
                touchstates[j] = 1;
            }
		}
	}
	#undef tana
	#undef tanb

	hide_t = timer_gettick() + 5000;

	//map to current user settings
	extern s_savedata savedata;
	#define pc(x) savedata.keys[0][x]
	keystate[pc(SDID_MOVEUP)] = touchstates[SDID_MOVEUP];
	keystate[pc(SDID_MOVEDOWN)] = touchstates[SDID_MOVEDOWN];
	keystate[pc(SDID_MOVELEFT)] = touchstates[SDID_MOVELEFT];
	keystate[pc(SDID_MOVERIGHT)] = touchstates[SDID_MOVERIGHT];
	keystate[pc(SDID_ATTACK)] = touchstates[SDID_ATTACK];
	keystate[pc(SDID_ATTACK2)] = touchstates[SDID_ATTACK2];
	keystate[pc(SDID_ATTACK3)] = touchstates[SDID_ATTACK3];
	keystate[pc(SDID_ATTACK4)] = touchstates[SDID_ATTACK4];
	keystate[pc(SDID_JUMP)] = touchstates[SDID_JUMP];
	keystate[pc(SDID_SPECIAL)] = touchstates[SDID_SPECIAL];
	keystate[pc(SDID_START)] = touchstates[SDID_START];
	keystate[pc(SDID_SCREENSHOT)] = touchstates[SDID_SCREENSHOT];
	#undef pc

	//use default value for touch key mapping
    keystate_def[default_keys[SDID_MOVEUP]]    = touchstates[SDID_MOVEUP];
    keystate_def[default_keys[SDID_MOVEDOWN]]  = touchstates[SDID_MOVEDOWN];
    keystate_def[default_keys[SDID_MOVELEFT]]  = touchstates[SDID_MOVELEFT];
    keystate_def[default_keys[SDID_MOVERIGHT]] = touchstates[SDID_MOVERIGHT];
    keystate_def[default_keys[SDID_ATTACK]]    = touchstates[SDID_ATTACK];
    keystate_def[default_keys[SDID_ATTACK2]]   = touchstates[SDID_ATTACK2];
    keystate_def[default_keys[SDID_ATTACK3]]   = touchstates[SDID_ATTACK3];
    keystate_def[default_keys[SDID_ATTACK4]]   = touchstates[SDID_ATTACK4];
    keystate_def[default_keys[SDID_JUMP]]      = touchstates[SDID_JUMP];
    keystate_def[default_keys[SDID_SPECIAL]]   = touchstates[SDID_SPECIAL];
    keystate_def[default_keys[SDID_START]]     = touchstates[SDID_START];
    keystate_def[default_keys[SDID_SCREENSHOT]] = touchstates[SDID_SCREENSHOT];

    keystate[CONTROL_ESC] = keystate_def[CONTROL_ESC] = touchstates[SDID_ESC];

    return;
}

int is_touch_area(float x, float y)
{
	int j;
	float tx, ty, tr;
	float r[MAXTOUCHB];
	float dirx, diry, circlea, circleb, tan;

	for(j=0; j<MAXTOUCHB; j++)
	{
		r[j] = br[j]*br[j]*(1.5*1.5);
	}
	dirx = (bx[SDID_MOVERIGHT]+bx[SDID_MOVELEFT])/2.0;
	diry = (by[SDID_MOVEUP]+by[SDID_MOVEDOWN])/2.0;
	circlea = bx[SDID_MOVERIGHT]-dirx-br[SDID_MOVEUP];
	circleb = bx[SDID_MOVERIGHT]-dirx+br[SDID_MOVEUP]*1.5;
	circlea *= circlea;
	circleb *= circleb;
	#define tana 0.577350f
	#define tanb 1.732051f
    tx = x-dirx;
    ty = y-diry;
    tr = tx*tx + ty*ty;
    //direction button logic is different, check a ring instead of individual buttons
    if(tr>circlea && tr<=circleb)
    {
        if(tx<0)
        {
            tan = ty/tx;
            if(tan>=-tana && tan<=tana)
            {
                return 1;
            }
            else if(tan<-tanb)
            {
                return 1;
            }
            else if(tan>tanb)
            {
                return 1;
            }
            else if(ty<0)
            {
                return 1;
            }
            else
            {
                return 1;
            }
        }
        else if(tx>0)
        {
            tan = ty/tx;
            if(tan>=-tana && tan<=tana)
            {
                return 1;
            }
            else if(tan<-tanb)
            {
                return 1;
            }
            else if(tan>tanb)
            {
                return 1;
            }
            else if(ty<0)
            {
                return 1;
            }
            else
            {
                return 1;
            }
        }
        else
        {
            if(ty>0)
            {
                return 1;
            }
            else
            {
                return 1;
            }
        }
    }
    //rest buttons
    for(j=0; j<MAXTOUCHB; j++)
    {
        if(j==SDID_MOVERIGHT || j==SDID_MOVEUP ||
            j==SDID_MOVELEFT || j==SDID_MOVEDOWN)
            continue;
        tx = x-bx[j];
        ty = y-by[j];
        tr = tx*tx + ty*ty;
        if(tr<=r[j])
        {
            return 1;
        }
    }
	#undef tana
	#undef tanb

	return 0;
}
#endif

int keyboard_getlastkey()
{
		int i, ret = lastkey;
		lastkey = 0;
		for(i = 0; i < JOY_LIST_TOTAL; i++) joysticks[i].Buttons = 0;
		return ret;
}


// Scan input for newly-pressed keys.
// Return value:
// 0  = no key was pressed
// >0 = key code for pressed key
// <0 = error
int control_scankey()
{
	static unsigned ready = 0;
	unsigned k = 0, j = 0;

	k = keyboard_getlastkey();
	j = lastjoy;
	lastjoy = 0;

#if 0
		 if(joysticks[0].Data) j = 1 + 0 * JOY_MAX_INPUTS + flag_to_index(joysticks[0].Data);
	else if(joysticks[1].Data) j = 1 + 1 * JOY_MAX_INPUTS + flag_to_index(joysticks[1].Data);
	else if(joysticks[2].Data) j = 1 + 2 * JOY_MAX_INPUTS + flag_to_index(joysticks[2].Data);
	else if(joysticks[3].Data) j = 1 + 3 * JOY_MAX_INPUTS + flag_to_index(joysticks[3].Data);
#endif

	if(ready && (k || j))
	{
		ready = 0;
		if(k) return k;
		if(j) return JOY_LIST_FIRST+j;
		else return -1;
	}
	ready = (!k || !j);
	return 0;
}

#ifdef __SWITCH__
/*
 * Vibration on Switch goes through libnx rather than SDL.
 *
 * SDL_HapticOpenFromJoystick opens nothing on this port, and the fallback,
 * SDL_JoystickRumble, returns success while the pad stays still. Measured on
 * firmware 22.5 with SDL 2.28.5: hidSendVibrationValues on the same pad in the
 * same run does vibrate.
 *
 * Handheld and detached controllers are separate vibration devices, so port 0
 * drives both and lets whichever one is attached respond.
 */

#define NX_VIB_PORTS    JOY_LIST_TOTAL
#define NX_VIB_SETS     2   /* handheld and pad, for port 0 */

static HidVibrationDeviceHandle nx_vib[NX_VIB_PORTS][NX_VIB_SETS][2];
static int  nx_vib_sets[NX_VIB_PORTS];      /* how many of the two are live */
static int  nx_vib_ready[NX_VIB_PORTS];     /* 0 untried, 1 done */
static u32  nx_vib_until[NX_VIB_PORTS];     /* SDL tick to stop at, 0 idle */

static void nx_vib_init(int port)
{
    HidNpadIdType id;
    u32 style;
    int sets = 0;

    nx_vib_ready[port] = 1;
    nx_vib_sets[port] = 0;

    if(port < 0 || port >= NX_VIB_PORTS)
    {
        return;
    }

    id = (HidNpadIdType)(HidNpadIdType_No1 + port);
    style = hidGetNpadStyleSet(id);

    /*
     * hidInitializeVibrationDevices takes one style tag, not a set, and the tag
     * has to match how the controller is attached. Before any input has been
     * seen the style reads back as 0, in which case JoyDual is the useful
     * guess: the handles still come back usable.
     */
    if(R_SUCCEEDED(hidInitializeVibrationDevices(nx_vib[port][sets], 2, id,
            (style & HidNpadStyleTag_NpadFullKey) ? HidNpadStyleTag_NpadFullKey
                                                  : HidNpadStyleTag_NpadJoyDual)))
    {
        sets++;
    }

    if(port == 0 &&
       R_SUCCEEDED(hidInitializeVibrationDevices(nx_vib[port][sets], 2,
            HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld)))
    {
        sets++;
    }

    nx_vib_sets[port] = sets;
}

static void nx_vib_send(int port, float amp)
{
    HidVibrationValue v[2];
    int k;

    for(k = 0; k < 2; k++)
    {
        v[k].amp_low   = amp;
        v[k].freq_low  = 160.0f;
        v[k].amp_high  = amp;
        v[k].freq_high = 320.0f;
    }

    for(k = 0; k < nx_vib_sets[port]; k++)
    {
        hidSendVibrationValues(nx_vib[port][k], v, 2);
    }
}

/* Vibration runs until it is told to stop, so expire it here, once a frame. */
static void nx_vib_update(void)
{
    u32 now = SDL_GetTicks();
    int port;

    for(port = 0; port < NX_VIB_PORTS; port++)
    {
        if(nx_vib_until[port] && now >= nx_vib_until[port])
        {
            nx_vib_send(port, 0.0f);
            nx_vib_until[port] = 0;
        }
    }
}

static void nx_vib_play(int port, float amp, int msec)
{
    if(port < 0 || port >= NX_VIB_PORTS || msec <= 0)
    {
        return;
    }

    if(!nx_vib_ready[port])
    {
        nx_vib_init(port);
    }

    if(!nx_vib_sets[port])
    {
        return;
    }

    nx_vib_send(port, amp);
    nx_vib_until[port] = SDL_GetTicks() + (u32)msec;
}
#endif

#if SDL2 && !defined(__SWITCH__)
/*
 * What the pad on this port is asking for, as FLAG_ bits, read through the
 * game controller API so the layout is the same on every pad SDL knows.
 *
 * OpenBOR binds one input per action, so a saved binding can take the d-pad
 * or the stick but not both, and taking either leaves the keyboard out. This
 * layer fills the gap without getting in the way of the bindings; see
 * control_update() for when it applies.
 *
 * The layout follows the Switch build's (control_switch.h) by position, so
 * the same finger does the same thing on either: the right face button
 * attacks, the bottom one is the second attack, the top one jumps, the left
 * one is special, the shoulders are attacks three and four (the triggers
 * repeat them) and Start starts. Escape is not part of the layout: on the
 * title menu it quits to the credits, so a stray press costs the session.
 * It lives on R3 of player one's pad instead, see control_update(), because
 * the debug menu off the pak list has no other way out.
 */
static u64 gamepad_flags(int port)
{
    SDL_GameController *pad = gamepad[port];
    u64 k = 0;
    int x, y;

    if(!pad || !SDL_GameControllerGetAttached(pad)) return 0;

    x = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX);
    y = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY);
    if(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP)    || y < -T_AXIS) k |= FLAG_MOVEUP;
    if(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN)  || y >  T_AXIS) k |= FLAG_MOVEDOWN;
    if(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT)  || x < -T_AXIS) k |= FLAG_MOVELEFT;
    if(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || x >  T_AXIS) k |= FLAG_MOVERIGHT;

    if(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_B)) k |= FLAG_ATTACK;
    if(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_A)) k |= FLAG_ATTACK2;
    if(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_Y)) k |= FLAG_JUMP;
    if(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_X)) k |= FLAG_SPECIAL;
    if(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_LEFTSHOULDER)
       || SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT)  > T_AXIS) k |= FLAG_ATTACK3;
    if(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)
       || SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > T_AXIS) k |= FLAG_ATTACK4;
    if(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_START)) k |= FLAG_START;

    return k;
}

// The player whose bindings name an input on this joystick port, or -1 when
// nobody's do. A pad someone has set up in the control menu is theirs; one
// nobody has is loose.
static int gamepad_owner(int port, s_playercontrols **playercontrols, int numplayers)
{
    int p, i, t;
    for(p = 0; p < numplayers; p++)
    {
        for(i = 0; i < JOY_MAX_INPUTS; i++)
        {
            t = playercontrols[p]->settings[i];
            if(t >= JOY_LIST_FIRST && t <= JOY_LIST_LAST
               && (t - JOY_LIST_FIRST - 1) / JOY_MAX_INPUTS == port)
            {
                return p;
            }
        }
    }
    return -1;
}

#define FLAG_DIRECTIONS (FLAG_MOVEUP | FLAG_MOVEDOWN | FLAG_MOVELEFT | FLAG_MOVERIGHT)

// Declared in openbor.c: true outside a level (but not on the select screen)
// and in the pause menu -- the screens that belong to the engine rather than
// to a particular player.
int allow_default_keys(void);

/*
 * The name to print on the engine's own screens (the pak list, the BGM
 * player, the log viewer) for one of the actions they listen to. Those
 * screens take any pad in the fixed layout of gamepad_flags(), or the
 * keyboard's default keys, so the name follows whichever is there: the
 * layout's button when a pad is attached, the key when none is. Under SDL2's
 * default the controller buttons are the ones that carry that letter, so a
 * Nintendo pad's B is the button printed B; PlayStation pads get their own
 * symbols' names.
 */
const char *control_menu_keyname(u64 flag)
{
    static const struct { u64 flag; SDL_GameControllerButton button; const char *key; } map[] = {
        { FLAG_ATTACK,  SDL_CONTROLLER_BUTTON_B,          "A" },
        { FLAG_ATTACK2, SDL_CONTROLLER_BUTTON_A,          "S" },
        { FLAG_JUMP,    SDL_CONTROLLER_BUTTON_Y,          "D" },
        { FLAG_SPECIAL, SDL_CONTROLLER_BUTTON_X,          "F" },
        { FLAG_ESC,     SDL_CONTROLLER_BUTTON_RIGHTSTICK, "Escape" },
    };
    SDL_GameController *pad = NULL;
    int port, i, ps;

    for(i = 0; i < (int)(sizeof(map) / sizeof(map[0])); i++)
    {
        if(map[i].flag == flag) break;
    }
    if(i == (int)(sizeof(map) / sizeof(map[0]))) return "?";

    if(usejoy)
    {
        for(port = 0; port < JOY_LIST_TOTAL && !pad; port++)
        {
            if(gamepad[port] && SDL_GameControllerGetAttached(gamepad[port])) pad = gamepad[port];
        }
    }
    if(!pad) return map[i].key;

    switch(SDL_GameControllerGetType(pad))
    {
        case SDL_CONTROLLER_TYPE_PS3:
        case SDL_CONTROLLER_TYPE_PS4:
        case SDL_CONTROLLER_TYPE_PS5:
            ps = 1;
            break;
        default:
            ps = 0;
    }
    switch(map[i].button)
    {
        case SDL_CONTROLLER_BUTTON_A: return ps ? "Cross"    : "A";
        case SDL_CONTROLLER_BUTTON_B: return ps ? "Circle"   : "B";
        case SDL_CONTROLLER_BUTTON_X: return ps ? "Square"   : "X";
        case SDL_CONTROLLER_BUTTON_Y: return ps ? "Triangle" : "Y";
        default:                      return "R3";
    }
}
#endif

void control_update(s_playercontrols ** playercontrols, int numplayers)
{
#ifdef __SWITCH__
    nx_vib_update();
#endif

	u64 k;
	unsigned i;
	int player;
	int t;
	s_playercontrols * pcontrols;
	Uint8* keystate = (Uint8*)SDL_GetKeyState(NULL); // Here retrieve keyboard state
	Uint8* keystate_def = (Uint8*)SDL_GetKeyState(NULL); // Here retrieve keyboard state for default

	getPads(keystate,keystate_def);

	for(player = 0; player < numplayers; player++){

		pcontrols = playercontrols[player];

		k = 0;

		for(i = 0; i < JOY_MAX_INPUTS; i++)
		{
			t = pcontrols->settings[i];
			if(t >= SDLK_FIRST && t < SDLK_LAST){
                if(keystate[t]) k |= (1<<i);
			}
		}

        //White Dragon: Set input from default keys overriding previous keys
        //Default keys are available just if no configured keys are pressed!
        if (player <= 0 && !k)
        {
            for(i = 0; i < JOY_MAX_INPUTS; i++)
            {
                t = default_control.settings[i];
                if(t >= SDLK_FIRST && t < SDLK_LAST){
                    if(keystate_def[t]) k |= (1<<i);
                }
            }
        }

		if(usejoy)
		{
			for(i = 0; i < JOY_MAX_INPUTS; i++)
			{
				t = pcontrols->settings[i];
				if(t >= JOY_LIST_FIRST && t <= JOY_LIST_LAST)
				{
					int portnum = (t-JOY_LIST_FIRST-1) / JOY_MAX_INPUTS;
					int shiftby = (t-JOY_LIST_FIRST-1) % JOY_MAX_INPUTS;
					if(portnum >= 0 && portnum <= JOY_LIST_TOTAL-1)
					{
						if((joysticks[portnum].Data >> shiftby) & 1) k |= (1<<i);
					}
				}
			}
		}
#if SDL2 && !defined(__SWITCH__)
		/*
		 * On the engine's own screens -- the pak list, the title and option
		 * menus, the control setup, the pause menu -- every pad drives, bound
		 * or not, in the fixed layout; nobody should need a keyboard to reach
		 * the screen where a pad is bound. Pads on ports past the last player
		 * fall to player one, which is fine there: menus read all players.
		 *
		 * In play the buttons are exactly what the player bound. Movement is
		 * the exception: a binding names either the d-pad or the stick, and a
		 * pad has both, so the player whose bindings name this pad also gets
		 * its d-pad and left stick as movement whichever one they bound. A pad
		 * nobody has bound contributes only Start, which is what opens the
		 * pause menu (and lets a newcomer join and go bind).
		 */
		if(usejoy)
		{
			int port, in_menus = allow_default_keys();
			for(port = 0; port < JOY_LIST_TOTAL; port++)
			{
				if(!gamepad[port]) continue;
				if(in_menus)
				{
					if((port < numplayers ? port : 0) != player) continue;
					k |= gamepad_flags(port);
					// Escape, on the stick button where it cannot be brushed
					// against, and only from the pad player one answers to.
					if(player == 0 && SDL_GameControllerGetButton(gamepad[port], SDL_CONTROLLER_BUTTON_RIGHTSTICK))
						k |= FLAG_ESC;
				}
				else
				{
					int owner = gamepad_owner(port, playercontrols, numplayers);
					if(owner == player)
						k |= gamepad_flags(port) & FLAG_DIRECTIONS;
					else if(owner < 0 && (port < numplayers ? port : 0) == player)
						k |= gamepad_flags(port) & FLAG_START;
				}
			}
		}
#endif
		pcontrols->kb_break = 0;
		pcontrols->newkeyflags = k & (~pcontrols->keyflags);
		pcontrols->keyflags = k;

		//if (player <= 0) debug_printf("hats: %d, axes: %d, data: %d",joysticks[0].Hats,joysticks[0].Axes,joysticks[0].Data);
	}
}

void control_rumble(int port, int ratio, int msec)
{
    #ifdef __SWITCH__
    // Neither SDL path reaches the hardware here, so go to libnx directly.
    nx_vib_play(port, ratio > 1 ? 1.0f : (float)ratio, msec);
    #elif SDL
    if (joystick[port] != NULL)
    {
        if(joystick_haptic[port] != NULL)
        {
            SDL_HapticRumblePlay(joystick_haptic[port], ratio, msec);
        }
    }
    #endif
}
