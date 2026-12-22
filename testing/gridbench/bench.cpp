/*
 ** gridbench: the real game (everything in src/ but the Amiga start-up and the network
 ** code) on the real NovaMesa rasteriser, without an Amiga. SDL is stubbed out, the clock
 ** moves on a fixed 20 ms a frame, and one scene at a time is timed and checked.
 **
 ** Usage: bench scene [frames] [ppm-prefix [every]]      (run from the game's data folder)
 */
#include "poly_nova.h"
#include <SDL/SDL_mixer.h>
#include <time.h>
#include <unistd.h>

extern "C" {
#include "libraries/Picasso96.h"
#include "amiga_mesa.h"
unsigned swap_sink;
}
#ifdef __m68k__
#include "model.h"
#else
static inline void model_begin(void) {}
static inline void model_end(const char *) {}
#endif

#define FRAME_TIME 20

/*****************************************************************************
 SDL
 *****************************************************************************/
static struct BitMap bitMap;
static struct RastPort rastPort = { &bitMap };
static struct Screen amigaScreen;
static struct Window window;
static AMesaContext *context = NULL;
static Uint32 ticks = 0;
static SDL_Surface surface;
static Mix_Chunk chunk;

extern "C" {
int SDL_Init(Uint32) { return 0; }
int SDL_InitSubSystem(Uint32) { return 0; }
void SDL_QuitSubSystem(Uint32) {}
void SDL_Quit(void) {}
char *SDL_GetError(void) { return (char*) "stub"; }
Uint32 SDL_GetTicks(void) { return ticks; }
int SDL_PollEvent(SDL_Event*) { return 0; }
void SDL_WM_SetCaption(const char*, const char*) {}
SDL_GrabMode SDL_WM_GrabInput(SDL_GrabMode) { return SDL_GRAB_ON; }
int SDL_ShowCursor(int) { return 0; }
void SDL_UpdateRect(SDL_Surface*, Sint32, Sint32, Uint32, Uint32) {}
int SDL_NumJoysticks(void) { return 1; }
SDL_Joystick *SDL_JoystickOpen(int) { return (SDL_Joystick*) &surface; }
const char *SDL_JoystickName(int) { return "stub"; }
int SDL_JoystickEventState(int) { return 0; }
void SDL_JoystickClose(SDL_Joystick*) {}
void SDL_PauseAudio(int) {}
void SDL_GL_SwapBuffers(void) { glFlush(); }

SDL_Surface *SDL_SetVideoMode(int width, int height, int, Uint32) {
	window.Width = width;
	window.Height = height;
	window.RPort = &rastPort;
	window.WScreen = &amigaScreen;
	context = amesa_create_context(&window);
	amesa_make_current(context);
	return &surface;
}

int Mix_OpenAudio(int, Uint16, int, int) { return 0; }
int Mix_AllocateChannels(int n) { return n; }
int Mix_QuerySpec(int*, Uint16*, int*) { return 1; }
Mix_Chunk *Mix_LoadWAV_RW(SDL_RWops*, int) { return &chunk; }
SDL_RWops *SDL_RWFromFile(const char*, const char*) { return NULL; }
Mix_Music *Mix_LoadMUS(const char*) { return (Mix_Music*) &chunk; }
void Mix_FreeChunk(Mix_Chunk*) {}
void Mix_FreeMusic(Mix_Music*) {}
int Mix_PlayChannelTimed(int, Mix_Chunk*, int, int) { return 0; }
int Mix_PlayMusic(Mix_Music*, int) { return 0; }
int Mix_FadeInMusic(Mix_Music*, int, int) { return 0; }
int Mix_FadeOutMusic(int) { return 0; }
int Mix_VolumeMusic(int) { return 0; }
int Mix_VolumeChunk(Mix_Chunk*, int) { return 0; }
int Mix_HaltMusic(void) { return 0; }
void Mix_PauseMusic(void) {}
void Mix_ResumeMusic(void) {}
int Mix_PausedMusic(void) { return 0; }
int Mix_Playing(int) { return 0; }
int Mix_PlayingMusic(void) { return 0; }
void Mix_CloseAudio(void) {}

void gluOrtho2D(GLdouble left, GLdouble right, GLdouble bottom, GLdouble top) { glOrtho(left, right, bottom, top, -1, 1); }

int NetworkConnect() { return 0; }
void NetworkDisconnect() {}
char* PerformHTTPSRequest(const char*, const char*, const char*) { return NULL; }
}

/*****************************************************************************
 Scenes
 *****************************************************************************/
class Blast: public ExplosiveObject {
public:
	Blast(float x, float y, ExplosionSize size, const NovaColor &color) : origin(x, y, 0), color(color) {
		setExplosionSize(size);
		setLightEmittingExplosion(true);
	}
	NovaVertex getExplosionOrigin() const { return origin; }
	const NovaColor& getExplosionColor() const { return color; }
private:
	NovaVertex origin;
	NovaColor color;
};

static void blast(PlayState *play, float x, float y, ExplosionSize size, int r, int g, int b) {
	Blast source(x, y, size, NovaColor(r, g, b));
	play->getExplosionController()->createExplosion(&source);
}

static void scene(PlayState *play, const char *name, int frame) {
	if (!strcmp(name, "one") && (frame == 5)) {
		blast(play, 13, 7, MEDIUM_EXPLOSION, 0, 200, 80);
	} else if (!strcmp(name, "corner") && (frame == 5)) {
		play->getCamera()->moveTo(60, 50, -120);
		play->getCamera()->calculateWorldToCameraMatrix();
		blast(play, 70, 55, LARGE_EXPLOSION, 255, 120, 0);
	} else if ((!strcmp(name, "busy") || !strcmp(name, "play")) && (frame % 8 == 5)) {
		// Six kills a second, all over the play field.
		static const signed char where[8][2] = { {-40, 20}, {30, -25}, {5, 45}, {-60, -40}, {55, 10}, {-10, -15}, {20, 30}, {-30, -50} };
		int n = (frame / 8) & 7;
		blast(play, where[n][0], where[n][1], (n & 1) ? MEDIUM_EXPLOSION : LARGE_EXPLOSION, (n & 1) ? 255 : 40, (n & 2) ? 200 : 60, (n & 4) ? 255 : 30);
	} else if (!strcmp(name, "bomb") && (frame == 5)) {
		play->getExplosionController()->triggerSmartBomb(NovaVertex(-20, 10, 0));
		for (int i = 0; i < 10; i++) {
			blast(play, (i * 17) - 80, ((i * 37) % 110) - 55, MEDIUM_EXPLOSION, 60 + (i * 15), 40, 200 - (i * 15));
		}
	} else if (!strcmp(name, "zoom") && (frame == 5)) {
		// All of the play field on the screen at once.
		play->getCamera()->moveTo(0, 0, -240);
		play->getCamera()->calculateWorldToCameraMatrix();
		play->getExplosionController()->triggerSmartBomb(NovaVertex(-20, 10, 0));
	} else if (!strcmp(name, "ring") && (frame == 5)) {
		play->getExplosionController()->triggerSmartBomb(NovaVertex(-20, 10, 0));
	} else if (!strcmp(name, "hole") && (frame == 0)) {
		BlackHole *hole = play->getAlienController()->blackHole;
		play->getAlienController()->addToList(hole);
		hole->moveTo(20, 10, 0);
	} else if (!strcmp(name, "hole") && (frame == 5)) {
		blast(play, -10, 0, MEDIUM_EXPLOSION, 0, 200, 80);
	}
}

static unsigned hashScreen(const char *ppm) {
	static unsigned char pixels[DISPLAY_WITDH * DISPLAY_HEIGHT * 4];
	unsigned hash = 2166136261u;

	glReadPixels(0, 0, DISPLAY_WITDH, DISPLAY_HEIGHT, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	for (unsigned i = 0; i < sizeof(pixels); i++) {
		hash = (hash ^ pixels[i]) * 16777619u;
	}

	if (ppm) {
		FILE *file = fopen(ppm, "wb");
		fprintf(file, "P6\n%d %d\n255\n", DISPLAY_WITDH, DISPLAY_HEIGHT);
		for (int y = DISPLAY_HEIGHT - 1; y >= 0; y--) {
			for (int x = 0; x < DISPLAY_WITDH; x++) {
				fwrite(&pixels[((y * DISPLAY_WITDH) + x) * 4], 1, 3, file);
			}
		}
		fclose(file);
	}

	return hash;
}

int main(int argc, char **argv) {
	const char *name = (argc > 1) ? argv[1] : "idle";
	int frames = (argc > 2) ? atoi(argv[2]) : 60;
	const char *prefix = (argc > 3) ? argv[3] : NULL;
	int every = (argc > 4) ? atoi(argv[4]) : 10;
	bool gridOnly = (getenv("GRIDONLY") != NULL);
	unsigned hash = 0;
	char path[300];

	srand(1);
	g_worldManager = new WorldManager();
	g_worldManager->load("");
	g_worldManager->setActiveState(PLAY_STATE);
	PlayState *play = g_worldManager->playState;

	// With aliens (and kills, as in busy): let the game run for a while with the player's shield up.
	bool aliens = !strcmp(name, "play");
	if (aliens) {
		play->player->setActive(true);
	}

	for (int frame = 0; frame < (aliens ? 250 : 1); frame++) {
		srand(frame);
		ticks += FRAME_TIME;
		if (aliens) {
			play->player->playerShield->setActive(true);
		}
		play->player->setActive(play->player->isActive() || aliens);
		play->resurrectionTimer = 0;
		play->update();
	}

	for (int frame = 0; frame < frames; frame++) {
		// The same random numbers each frame, whatever was drawn in the last one.
		srand(frame + 1000);
		ticks += FRAME_TIME;
		play->resurrectionTimer = 0;
		scene(play, name, frame);

		if (frame == 5) {
			model_begin();
		}

		if (gridOnly) {
			play->explosionController->update(FRAME_TIME / 100.0f);
			play->playAreaController->grid->update(FRAME_TIME / 100.0f);
			glClear(GL_COLOR_BUFFER_BIT);
			glBegin(GL_LINES);
			play->playAreaController->grid->draw();
			glEnd();
			glFlush();
		} else {
			play->update();
			g_worldManager->displayManager->begin();
			play->draw();
			g_worldManager->displayManager->end();
		}

		if (prefix && (frame >= 5) && (((frame - 5) % every) == 0)) {
			snprintf(path, sizeof(path), "%s_%s_%03d.ppm", prefix, name, frame);
			hash ^= hashScreen(path);
		}
	}

	model_end(name);
	hash ^= hashScreen(NULL);
	printf("%s %d frames [%08x]\n", name, frames - 5, hash);
	fflush(stdout);
	_exit(0);
}
