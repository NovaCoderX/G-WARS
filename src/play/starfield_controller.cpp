// PolyNova3D (version 3.3)
/***************************************************************
 Copyright (C) 1999 Novasoft Consulting

 This library is free software; you can redistribute it and/or
 modify it under the terms of the GNU Library General Public
 License as published by the Free Software Foundation; either
 version 2 of the License, or (at your option) any later version.

 This library is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 Library General Public License for more details.

 You should have received a copy of the GNU Library General Public
 License along with this library; if not, write to the Free
 Software Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 *****************************************************************/

#include "poly_nova.h"

#define DEFAULT_NUM_STARS 100
#define MIN_NUM_STARS 0
#define MAX_NUM_STARS 1000

// Depths are in world units behind the play field. Any nearer and the stars would move with
// the grid, much further away and they would hardly move at all.
#define DEFAULT_NEAR_DEPTH 100
#define DEFAULT_FAR_DEPTH 300
#define MIN_DEPTH 50
#define MAX_DEPTH 1000

// What the starfield is made of (percent), the rest are single points.
#define TWINKLE_STAR_PERCENT 30
#define BLENDED_STAR_PERCENT 10

// The larger stars only look right within a certain distance band. The blended stars are the
// biggest and the brightest so they are the closest ones.
#define TWINKLE_BAND_NEAR 180
#define TWINKLE_BAND_FAR 280
#define BLENDED_BAND_NEAR 100
#define BLENDED_BAND_FAR 180

// How bright the furthest stars are compared to the closest ones.
#define FAR_BRIGHTNESS 0.4f

// How far the camera is from the play field (when it isn't zoomed out).
#define CAMERA_DISTANCE 120

static int getCheckedInt(const char *key, int defaultValue, int minValue, int maxValue) {
	int value = g_worldManager->getYamlish()->getInt(key, defaultValue);
	int checked = value;

	if (checked < minValue) {
		checked = minValue;
	} else if (checked > maxValue) {
		checked = maxValue;
	}

	if (checked != value) {
		logWarningMessage("%s has to be from %d to %d, using %d instead of %d\n", key, minValue, maxValue, checked, value);
	}

	return checked;
}

static inline float clampDepth(float depth, float minDepth, float maxDepth) {
	if (depth < minDepth) {
		return minDepth;
	}

	return (depth > maxDepth) ? maxDepth : depth;
}

StarfieldController::StarfieldController(PlayState* playState) {
	this->playState = playState;
	nearDepth = DEFAULT_NEAR_DEPTH;
	farDepth = DEFAULT_FAR_DEPTH;
}

StarfieldController::~StarfieldController() {
	for (Star* star : stars) {
		delete star;
	}

	stars.clear();
}

void StarfieldController::init() {
	Yamlish* yamlish = g_worldManager->getYamlish();

	// Create the starfield if enabled.
	bool enabled = yamlish->getBool("starfield.enabled", true);
	if (enabled) {
		int numStars = getCheckedInt("starfield.density", DEFAULT_NUM_STARS, MIN_NUM_STARS, MAX_NUM_STARS);
		nearDepth = getCheckedInt("starfield.depth.near", DEFAULT_NEAR_DEPTH, MIN_DEPTH, MAX_DEPTH);
		farDepth = getCheckedInt("starfield.depth.far", DEFAULT_FAR_DEPTH, MIN_DEPTH, MAX_DEPTH);
		if (nearDepth > farDepth) {
			logWarningMessage("starfield.depth.near is further away than starfield.depth.far, swapping them\n");
			std::swap(nearDepth, farDepth);
		}

		int numTwinkleStars = (numStars * TWINKLE_STAR_PERCENT) / 100;
		int numBlendedStars = (numStars * BLENDED_STAR_PERCENT) / 100;

		this->createStars(POINT_STAR, (numStars - numTwinkleStars - numBlendedStars), nearDepth, farDepth);
		this->createStars(TWINKLE_STAR, numTwinkleStars, TWINKLE_BAND_NEAR, TWINKLE_BAND_FAR);
		this->createStars(BLENDED_STAR, numBlendedStars, BLENDED_BAND_NEAR, BLENDED_BAND_FAR);
	}
}

/*
 ** Scatter some stars at random depths within a distance band.
 */
void StarfieldController::createStars(StarType starType, int numStars, float bandNear, float bandFar) {
	// The band can be partly (or completely) outside of the starfield, use whatever is closest.
	bandNear = clampDepth(bandNear, nearDepth, farDepth);
	bandFar = clampDepth(bandFar, nearDepth, farDepth);

	// The camera stops following the player when it can see a border, so this is as far as it
	// moves from the center.
	float viewX = ((DISPLAY_WITDH / 2) / (float) CAMERA_HDF);
	float viewY = ((DISPLAY_HEIGHT / 2) / (float) CAMERA_VDF);
	float travelX = (VERTICAL_BORDER_POSITION - (CAMERA_DISTANCE * viewX));
	float travelY = (HORIZONTAL_BORDER_POSITION - (CAMERA_DISTANCE * viewY));

	for (int i = 0; i < numStars; i++) {
		NovaVertex position;
		float brightness = 1;

		position.z = bandNear + ((bandFar - bandNear) * float_rand(0, 1));

		// The further away it is the more of the starfield we can see, this always fills the screen.
		float extentX = ((position.z + CAMERA_DISTANCE) * viewX) + travelX;
		float extentY = ((position.z + CAMERA_DISTANCE) * viewY) + travelY;
		position.x = float_rand(-extentX, extentX);
		position.y = float_rand(-extentY, extentY);

		// The closest stars are the brightest.
		if (farDepth > nearDepth) {
			brightness -= ((1.0f - FAR_BRIGHTNESS) * ((position.z - nearDepth) / (farDepth - nearDepth)));
		}

		Star* star = new Star(playState);
		star->init(starType, position, brightness);
		stars.push_back(star);
	}
}

void StarfieldController::syncOptions() {
	Yamlish* yamlish = g_worldManager->getYamlish();
	bool enabled = yamlish->getBool("starfield.enabled", true);
	if (enabled) {
		logMessage("Starfield enabled\n");
		if (stars.empty()) {
			this->init();
		}
	} else {
		logMessage("Starfield disabled\n");
		if (!stars.empty()) {
			for (Star* star : stars) {
				delete star;
			}

			stars.clear();
		}
	}
}

void StarfieldController::update(float elapsedTime) {
	for (Star* star : stars) {
		star->update(elapsedTime);
	}
}

void StarfieldController::draw() {
	for (Star* star : stars) {
		if (star->isVisible()) {
			star->draw();
		}
	}
}

