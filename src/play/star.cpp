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

// How long a twinkle star takes to fade by a full 255 shades (a tick is 1/10 s).
#define TWINKLE_DURATION 30

static NovaColor scaleColor(const NovaColor &color, float amount) {
	NovaColor result = color;
	result *= amount;
	return result;
}

// Drawn in screen space so that the pixels around the center are always right next to it,
// whatever the depth of the star.
static inline void drawFourPixels(const DisplayVertex &center, int distance) {
	glVertex2i(center.x + distance, center.y);
	glVertex2i(center.x, center.y - distance);
	glVertex2i(center.x - distance, center.y);
	glVertex2i(center.x, center.y + distance);
}

static inline void drawFourCorners(const DisplayVertex &center) {
	glVertex2i(center.x + 1, center.y + 1);
	glVertex2i(center.x + 1, center.y - 1);
	glVertex2i(center.x - 1, center.y - 1);
	glVertex2i(center.x - 1, center.y + 1);
}

Star::Star(PlayState* playState) {
	this->playState = playState;
	starType = POINT_STAR;
	increasingColor = false;
}

void Star::init(StarType starType, const NovaVertex &positionWCS, float brightness) {
	this->starType = starType;
	this->moveTo(positionWCS);

	if (starType == BLENDED_STAR) {
		static const NovaColor blue(60, 110, 255);
		static const NovaColor pink(255, 70, 160);
		static const NovaColor paleBlue(155, 180, 255);
		static const NovaColor palePink(255, 160, 205);
		bool isBlue = (rand() & 1);
		const NovaColor &edge = isBlue ? blue : pink;

		centerColor = scaleColor(NovaColor(255, 255, 255), brightness);
		innerColor = scaleColor(isBlue ? paleBlue : palePink, brightness * 0.7f);
		cornerColor = scaleColor(edge, brightness * 0.45f);
		tipColor = scaleColor(edge, brightness * 0.35f);
	} else {
		highColor = scaleColor(NovaColor(200, 200, 200), brightness);
		centerColor = highColor;

		if (starType == TWINKLE_STAR) {
			// Randomize the strength of the outer pixels.
			innerColor = scaleColor(highColor, float_rand(0.1f, 0.4f));

			// Start each star at a different point, or they would all twinkle together.
			centerColor *= float_rand(0, 1);
			increasingColor = (rand() & 1);
		}
	}
}

void Star::update(float elapsedTime) {
	static const NovaColor black;

	// Need to transform this object's location into a CCS location, this will then be the
	// center point for the star.
	positionCCS = playState->getCamera()->getPositionCCS(this);

	visible = checkProjectedPoint(positionCCS);
	if (visible && (starType == TWINKLE_STAR)) {
		// Twinkle - color cycle
		if (increasingColor) {
			if (centerColor.brighten((elapsedTime / TWINKLE_DURATION), highColor)) {
				increasingColor = false;
			}
		} else {
			if (centerColor.fade((elapsedTime / TWINKLE_DURATION), black)) {
				increasingColor = true;
			}
		}
	}
}

void Star::draw() {
	DisplayVertex center;

	center.x = horizontalProject(positionCCS.x, positionCCS.z);
	center.y = verticalProject(positionCCS.y, positionCCS.z);

	glColor3fv(centerColor.data);
	glVertex2i(center.x, center.y);

	if (starType == POINT_STAR) {
		return;
	}

	glColor3fv(innerColor.data);
	drawFourPixels(center, 1);

	if (starType == BLENDED_STAR) {
		glColor3fv(cornerColor.data);
		drawFourCorners(center);

		glColor3fv(tipColor.data);
		drawFourPixels(center, 2);
	}
}
