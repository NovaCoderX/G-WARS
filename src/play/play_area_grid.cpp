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

// The furthest (in world units) that ripples can push a point, however many of them meet.
// Has to be less than GRID_POINT_SPACING or the grid could fold over itself.
#define MAX_RIPPLE_OFFSET 8.0f

// How far an explosion pushes the grid as a fraction of the explosion's final size, and
// the limits of that push. With the settings in G-WARS.yaml that is about 4 for a medium
// explosion, 5 for a large one and 6 for a massive one.
#define EXPLOSION_RIPPLE_FACTOR 0.021f
#define MIN_EXPLOSION_RIPPLE 2.0f
#define MAX_EXPLOSION_RIPPLE 6.0f

// Half the width of an explosion's ripple. The points are 10 apart, anything much narrower
// than this would slip between them.
#define EXPLOSION_RIPPLE_WIDTH 20.0f

#define SMART_BOMB_RIPPLE 6.0f
#define SMART_BOMB_RIPPLE_WIDTH 20.0f

// Points with an even index are on a grid line. The first and last row and column are left
// out because that is where the play area borders are drawn.
#define FIRST_LINE 2
#define LAST_ROW (GRID_POINTS_Y - 3)
#define LAST_COLUMN (GRID_POINTS_X - 3)

static inline float gridPositionX(int x) {
	return (float) ((x * GRID_POINT_SPACING) - VERTICAL_BORDER_POSITION);
}

static inline float gridPositionY(int y) {
	return (float) ((y * GRID_POINT_SPACING) - HORIZONTAL_BORDER_POSITION);
}

static inline float clampOffset(float value) {
	if (value > MAX_RIPPLE_OFFSET) {
		return MAX_RIPPLE_OFFSET;
	}

	if (value < -MAX_RIPPLE_OFFSET) {
		return -MAX_RIPPLE_OFFSET;
	}

	return value;
}

/*
 ** The shape of a ripple: pushes outwards at the ring itself and pulls back a little on
 ** either side of it, fading to nothing at the edges.
 **
 ** Position is the distance from the ring (-1 to 1).
 */
static inline float rippleProfile(float position) {
	float squared = (position * position);
	float window = (1.0f - squared);

	return (window * window) * (1.0f - (4.0f * squared));
}

PlayAreaGrid::PlayAreaGrid(PlayState* playState) {
	this->playState = playState;

	// Nothing to draw until the first update.
	firstX = firstY = 0;
	lastX = lastY = -1;
}

void PlayAreaGrid::init() {
	lineColor = NovaColor(16, 16, 16);
}

void PlayAreaGrid::update(float elapsedTime) {
	GLint displayX[GRID_POINTS_X];
	GLint displayY[GRID_POINTS_Y];

	// The camera never rotates and the grid is flat, so going from WCS to CCS is just an
	// offset and every point has the same depth.
	NovaVertex cameraOffset = playState->getCamera()->getWorldToCameraMatrix().GetTranslation();

	// Work out which points can be seen, with enough of a margin that a point just outside
	// of the screen can still be pushed into it.
	float extentX = ((DISPLAY_WITDH / 2) * cameraOffset.z / (float) CAMERA_HDF) + MAX_RIPPLE_OFFSET;
	float extentY = ((DISPLAY_HEIGHT / 2) * cameraOffset.z / (float) CAMERA_VDF) + MAX_RIPPLE_OFFSET;
	firstX = (int) ((-extentX - cameraOffset.x + VERTICAL_BORDER_POSITION) / GRID_POINT_SPACING);
	lastX = (int) ((extentX - cameraOffset.x + VERTICAL_BORDER_POSITION) / GRID_POINT_SPACING) + 1;
	firstY = (int) ((-extentY - cameraOffset.y + HORIZONTAL_BORDER_POSITION) / GRID_POINT_SPACING);
	lastY = (int) ((extentY - cameraOffset.y + HORIZONTAL_BORDER_POSITION) / GRID_POINT_SPACING) + 1;

	if (firstX < 0) {
		firstX = 0;
	}

	if (lastX > (GRID_POINTS_X - 1)) {
		lastX = (GRID_POINTS_X - 1);
	}

	if (firstY < 0) {
		firstY = 0;
	}

	if (lastY > (GRID_POINTS_Y - 1)) {
		lastY = (GRID_POINTS_Y - 1);
	}

	// A resting point only needs one projection per row and one per column.
	for (int x = firstX; x <= lastX; x++) {
		displayX[x] = horizontalProject(gridPositionX(x) + cameraOffset.x, cameraOffset.z);
	}

	for (int y = firstY; y <= lastY; y++) {
		displayY[y] = verticalProject(gridPositionY(y) + cameraOffset.y, cameraOffset.z);
	}

	// Reset.
	for (int y = firstY; y <= lastY; y++) {
		for (int x = firstX; x <= lastX; x++) {
			GridPoint* point = &points[y][x];
			point->offsetX = 0;
			point->offsetY = 0;
			point->lightSum = lineColor;
			point->display.x = displayX[x];
			point->display.y = displayY[y];
			point->resting = true;
		}
	}

	// A smart bomb destroys everything at once, so its own ripple replaces all of theirs.
	const SmartBombWave* wave = playState->getExplosionController()->getSmartBombWave();
	if (wave->isActive()) {
		this->applySmartBomb(wave);
	}

	const Explosion* explosion = playState->getExplosionController()->getFirstExplosion();
	while (explosion) {
		if (explosion->isVisible() && explosion->isLightEmitting()) {
			this->applyExplosion(explosion, !wave->isActive());
		}

		explosion = explosion->nextInList;
	}

	// Darkness goes last because it overrides any light.
	const BlackHole* blackHole = playState->getAlienController()->getVisibleBlackHole();
	if (blackHole) {
		this->applyBlackHole(blackHole);
	}

	// Move the points that were pushed.
	for (int y = firstY; y <= lastY; y++) {
		for (int x = firstX; x <= lastX; x++) {
			GridPoint* point = &points[y][x];
			if (point->resting || ((point->offsetX == 0) && (point->offsetY == 0))) {
				continue;
			}

			// The ends of the lines stay attached to the borders.
			if ((x == 0) || (x == (GRID_POINTS_X - 1)) || (y == 0) || (y == (GRID_POINTS_Y - 1))) {
				continue;
			}

			point->display.x = horizontalProject(gridPositionX(x) + clampOffset(point->offsetX) + cameraOffset.x, cameraOffset.z);
			point->display.y = verticalProject(gridPositionY(y) + clampOffset(point->offsetY) + cameraOffset.y, cameraOffset.z);
		}
	}
}

/*
 ** Find the visible points that are within a square around the center, returns false if there
 ** are none. Can include a point just outside of it, the callers check the distance anyway.
 */
bool PlayAreaGrid::clampToVisible(const NovaVertex &centerWCS, float radius, int &x0, int &x1, int &y0, int &y1) const {
	x0 = (int) ((centerWCS.x - radius + VERTICAL_BORDER_POSITION) / GRID_POINT_SPACING);
	x1 = (int) ((centerWCS.x + radius + VERTICAL_BORDER_POSITION) / GRID_POINT_SPACING);
	y0 = (int) ((centerWCS.y - radius + HORIZONTAL_BORDER_POSITION) / GRID_POINT_SPACING);
	y1 = (int) ((centerWCS.y + radius + HORIZONTAL_BORDER_POSITION) / GRID_POINT_SPACING);

	if (x0 < firstX) {
		x0 = firstX;
	}

	if (x1 > lastX) {
		x1 = lastX;
	}

	if (y0 < firstY) {
		y0 = firstY;
	}

	if (y1 > lastY) {
		y1 = lastY;
	}

	return ((x0 <= x1) && (y0 <= y1));
}

/*
 ** Light up everything inside of the explosion and push the grid away from its edge.
 */
void PlayAreaGrid::applyExplosion(const Explosion* explosion, bool ripple) {
	int x0, x1, y0, y1;
	NovaVertex origin = explosion->getPositionWCS();
	float lightRadius = explosion->getBoundingSphere();
	float lightRadiusSquared = (lightRadius * lightRadius);
	float outerRadius = lightRadius;
	float innerRadiusSquared = 0;
	float amplitude = 0;

	if (ripple) {
		outerRadius += EXPLOSION_RIPPLE_WIDTH;

		float innerRadius = (lightRadius - EXPLOSION_RIPPLE_WIDTH);
		if (innerRadius > 0) {
			innerRadiusSquared = (innerRadius * innerRadius);
		}

		amplitude = (explosion->getFinalBoundingSphere() * EXPLOSION_RIPPLE_FACTOR);
		if (amplitude < MIN_EXPLOSION_RIPPLE) {
			amplitude = MIN_EXPLOSION_RIPPLE;
		} else if (amplitude > MAX_EXPLOSION_RIPPLE) {
			amplitude = MAX_EXPLOSION_RIPPLE;
		}

		// Dies away faster than the light does, or the grid never settles in a busy fight.
		amplitude *= (explosion->getRemainingLife() * explosion->getRemainingLife());

		// Builds up as the ring opens, so the grid doesn't jump on the first frame.
		if (lightRadius < EXPLOSION_RIPPLE_WIDTH) {
			amplitude *= (lightRadius / EXPLOSION_RIPPLE_WIDTH);
		}
	}

	if (!this->clampToVisible(origin, outerRadius, x0, x1, y0, y1)) {
		return;
	}

	float outerRadiusSquared = (outerRadius * outerRadius);
	for (int y = y0; y <= y1; y++) {
		float dy = (gridPositionY(y) - origin.y);
		float dySquared = (dy * dy);

		// Between two rows only the points on the columns are drawn.
		int step = (y & 1) ? 2 : 1;
		for (int x = (y & 1) ? ((x0 + 1) & ~1) : x0; x <= x1; x += step) {
			float dx = (gridPositionX(x) - origin.x);
			float distanceSquared = ((dx * dx) + dySquared);

			// Reject the corners of the square without a square root.
			if (distanceSquared >= outerRadiusSquared) {
				continue;
			}

			GridPoint* point = &points[y][x];
			if (distanceSquared < lightRadiusSquared) {
				point->lightSum += explosion->getColor();
				point->resting = false;
			}

			if (ripple && (distanceSquared > innerRadiusSquared)) {
				float distance = sqrtf(distanceSquared);
				float push = (amplitude * rippleProfile((distance - lightRadius) * (1.0f / EXPLOSION_RIPPLE_WIDTH))) / distance;
				point->offsetX += (dx * push);
				point->offsetY += (dy * push);
				point->resting = false;
			}
		}
	}
}

/*
 ** The same for the smart bomb's shockwave, which has a glowing wake instead of being lit all
 ** the way through.
 */
void PlayAreaGrid::applySmartBomb(const SmartBombWave* wave) {
	int x0, x1, y0, y1;
	const NovaVertex &origin = wave->getOriginWCS();
	float radius = wave->getRadius();
	float outerRadius = (radius + SMART_BOMB_RIPPLE_WIDTH);
	float innerRadius = (radius - wave->getLightTrail());
	float innerRadiusSquared = (innerRadius > 0) ? (innerRadius * innerRadius) : 0;
	float outerRadiusSquared = (outerRadius * outerRadius);

	float amplitude = (SMART_BOMB_RIPPLE * wave->getBrightness());
	if (radius < SMART_BOMB_RIPPLE_WIDTH) {
		amplitude *= (radius / SMART_BOMB_RIPPLE_WIDTH);
	}

	if (!this->clampToVisible(origin, outerRadius, x0, x1, y0, y1)) {
		return;
	}

	for (int y = y0; y <= y1; y++) {
		float dy = (gridPositionY(y) - origin.y);
		float dySquared = (dy * dy);

		int step = (y & 1) ? 2 : 1;
		for (int x = (y & 1) ? ((x0 + 1) & ~1) : x0; x <= x1; x += step) {
			float dx = (gridPositionX(x) - origin.x);
			float distanceSquared = ((dx * dx) + dySquared);

			// Most points are nowhere near the ring: reject them without a square root.
			if ((distanceSquared <= innerRadiusSquared) || (distanceSquared >= outerRadiusSquared)) {
				continue;
			}

			GridPoint* point = &points[y][x];
			float distance = sqrtf(distanceSquared);
			float delta = (distance - radius);

			wave->applyLighting(delta, point->lightSum);
			if (delta > -SMART_BOMB_RIPPLE_WIDTH) {
				float push = (amplitude * rippleProfile(delta * (1.0f / SMART_BOMB_RIPPLE_WIDTH))) / distance;
				point->offsetX += (dx * push);
				point->offsetY += (dy * push);
			}

			point->resting = false;
		}
	}
}

/*
 ** No light escapes from a black hole.
 */
void PlayAreaGrid::applyBlackHole(const BlackHole* blackHole) {
	int x0, x1, y0, y1;
	NovaVertex origin = blackHole->getPositionWCS();
	float radius = blackHole->getBoundingSphere();

	if (!this->clampToVisible(origin, radius, x0, x1, y0, y1)) {
		return;
	}

	for (int y = y0; y <= y1; y++) {
		float dy = (gridPositionY(y) - origin.y);
		for (int x = x0; x <= x1; x++) {
			float dx = (gridPositionX(x) - origin.x);
			if (((dx * dx) + (dy * dy)) < (radius * radius)) {
				points[y][x].lightSum.reset();
				points[y][x].resting = false;
			}
		}
	}
}

void PlayAreaGrid::draw() {
	int first;

	// Rows.
	first = (firstY + 1) & ~1;
	if (first < FIRST_LINE) {
		first = FIRST_LINE;
	}

	for (int y = first; (y <= lastY) && (y <= LAST_ROW); y += 2) {
		this->drawLine(&points[y][firstX], 1, (lastX - firstX));
	}

	// Columns.
	first = (firstX + 1) & ~1;
	if (first < FIRST_LINE) {
		first = FIRST_LINE;
	}

	for (int x = first; (x <= lastX) && (x <= LAST_COLUMN); x += 2) {
		this->drawLine(&points[firstY][x], GRID_POINTS_X, (lastY - firstY));
	}
}

/*
 ** Draw one row or column, joining up the segments between points that are at rest because
 ** they are all in line and all the same color.
 **
 ** Mesa draws a line that has been clipped by the right or the top of the screen (all of it,
 ** not just the end) through its slow path, so the segment that leaves the screen is always
 ** left on its own.
 */
void PlayAreaGrid::drawLine(const GridPoint* point, int stride, int numSegments) const {
	const GridPoint* start = point;

	glColor3fv(start->lightSum.data);

	for (int i = 1; i <= numSegments; i++) {
		const GridPoint* end = (point + (i * stride));

		if ((i < numSegments) && start->resting && end->resting) {
			const GridPoint* next = (end + stride);
			if (next->resting && (next->display.x < DISPLAY_WITDH) && (next->display.y < DISPLAY_HEIGHT)) {
				continue;
			}
		}

		// The current color is always the start point's (it was the end of the last segment).
		glVertex2i(start->display.x, start->display.y);

		if (!start->resting || !end->resting) {
			glColor3fv(end->lightSum.data);
		}

		glVertex2i(end->display.x, end->display.y);

		start = end;
	}
}
