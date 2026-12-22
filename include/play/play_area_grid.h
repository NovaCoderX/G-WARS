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
#ifndef __PLAY_AREA_GRID_H
#define __PLAY_AREA_GRID_H

// The grid lines are 20 world units apart. The points are 10 apart, so every line has an
// extra vertex halfway between each pair of crossings.
#define GRID_POINT_SPACING 10
#define GRID_POINTS_X ((2 * VERTICAL_BORDER_POSITION / GRID_POINT_SPACING) + 1)
#define GRID_POINTS_Y ((2 * HORIZONTAL_BORDER_POSITION / GRID_POINT_SPACING) + 1)

/*
 ** The play field grid.
 **
 ** The rows and columns share one lattice of points, so where they cross the lighting and
 ** the ripples are only worked out once. Points that are neither lit nor displaced are
 ** joined up into a single long line, so the extra vertices only cost something while (and
 ** where) something is happening.
 */
class PlayAreaGrid {
public:
	PlayAreaGrid(PlayState* playState);

	void init();
	void update(float elapsedTime);
	void draw();

private:
	struct GridPoint {
		// How far the ripples have pushed this point (in world units).
		float offsetX;
		float offsetY;

		// The sum of all light to 'hit' this point (this frame).
		NovaColor lightSum;

		// Projected position.
		DisplayVertex display;

		// Neither lit nor displaced this frame.
		bool resting;
	};

	PlayState* playState;
	NovaColor lineColor;

	GridPoint points[GRID_POINTS_Y][GRID_POINTS_X];

	// The range of points that can be seen this frame (inclusive).
	int firstX, lastX;
	int firstY, lastY;

	bool clampToVisible(const NovaVertex &centerWCS, float radius, int &x0, int &x1, int &y0, int &y1) const;
	void applyExplosion(const Explosion* explosion, bool ripple);
	void applySmartBomb(const SmartBombWave* wave);
	void applyBlackHole(const BlackHole* blackHole);
	void drawLine(const GridPoint* point, int stride, int numSegments) const;
};

#endif // __PLAY_AREA_GRID_H
