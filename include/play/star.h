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
#ifndef __STAR_H
#define __STAR_H

enum StarType {
	POINT_STAR = 0,		// A single grey pixel.
	TWINKLE_STAR = 1,	// A grey center that fades in and out, with four dim pixels around it.
	BLENDED_STAR = 2	// A white center that blends into blue or pink.
};

class Star: public MatrixObject {
public:
	Star(PlayState* playState);

	// Brightness is from 0 to 1.
	void init(StarType starType, const NovaVertex &positionWCS, float brightness);
	void update(float elapsedTime);
	void draw();

private:
	PlayState* playState;
	StarType starType;
	NovaVertex positionCCS;

	NovaColor centerColor;
	NovaColor innerColor;	// The four pixels next to the center.
	NovaColor cornerColor;	// The four pixels diagonal to the center (blended stars only).
	NovaColor tipColor;		// The four pixels furthest from the center (blended stars only).

	// Only used by the twinkle stars.
	NovaColor highColor;
	bool increasingColor;
};

#endif // __STAR_H
