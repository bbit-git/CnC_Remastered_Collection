#ifdef USE_RENDER_BRIDGE
extern float Render_Get_World_Zoom();
#endif
//
// Copyright 2020 Electronic Arts Inc.
//
// TiberianDawn.DLL and RedAlert.dll and corresponding source code is free
// software: you can redistribute it and/or modify it under the terms of
// the GNU General Public License as published by the Free Software Foundation,
// either version 3 of the License, or (at your option) any later version.

// TiberianDawn.DLL and RedAlert.dll and corresponding source code is distributed
// in the hope that it will be useful, but with permitted additional restrictions
// under Section 7 of the GPL. See the GNU General Public License in LICENSE.TXT
// distributed with this program. You should have received a copy of the
// GNU General Public License along with permitted additional restrictions
// with this program. If not, see https://github.com/electronicarts/CnC_Remastered_Collection

/* $Header: /CounterStrike/SCROLL.CPP 1     3/03/97 10:25a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S               ***
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer                                            *
 *                                                                                             *
 *                    File Name : SCROLL.CPP                                                   *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic                                                *
 *                                                                                             *
 *                   Start Date : 01/08/95                                                     *
 *                                                                                             *
 *                  Last Update : August 25, 1995 [JLB]                                        *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions:                                                                                  *
 *   ScrollClass::AI -- Handles scroll AI processing.                                          *
 *   ScrollClass::ScrollClass -- Constructor for the scroll class object.                      *
 *   ScrollClass::Set_Autoscroll -- Turns autoscrolling on or off.                             *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#include "function.h"

#ifdef WIN32
#define	SCROLL_DELAY	1
#else
#define	SCROLL_DELAY	2
#endif

CDTimerClass<SystemTimerClass> ScrollClass::Counter;


/***********************************************************************************************
 * ScrollClass::ScrollClass -- Constructor for the scroll class object.                        *
 *                                                                                             *
 *    This is the constructor for the scroll class object.                                     *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   08/10/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
ScrollClass::ScrollClass(void) :
	IsAutoScroll(true),
	IsMidDragging(false),
	MidDragAnchorX(0),
	MidDragAnchorY(0)
{
	Counter = SCROLL_DELAY;
	Inertia = 0;
}


/***********************************************************************************************
 * ScrollClass::AI -- Handles scroll AI processing.                                            *
 *                                                                                             *
 *    This routine is called every game frame for purposes of input processing.                *
 *                                                                                             *
 * INPUT:   input    -- Reference to the keyboard/mouse event that just occurred.              *
 *                                                                                             *
 *          x,y      -- The mouse coordinates.                                                 *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   08/10/1995 JLB : Created.                                                                 *
 *   08/10/1995 JLB : Revamped for free smooth scrolling.                                      *
 *   08/25/1995 JLB : Handles new scrolling option.                                            *
 *=============================================================================================*/
#define	EVA_WIDTH		80
void ScrollClass::AI(KeyNumType &input, int x, int y)
{
	static DirType direction;
	bool player_scrolled = false;

	int sw = SeenBuff.Get_Width();
	int sh = SeenBuff.Get_Height();

	/*
	**	Middle mouse button drag scrolling.
	**	Press middle button to set anchor, drag to scroll map proportionally.
	*/
	if ((input & ~KN_RLSE_BIT) == KN_MMOUSE) {
		if (input & KN_RLSE_BIT) {
			IsMidDragging = false;
		} else {
			IsMidDragging = true;
			MidDragAnchorX = x;
			MidDragAnchorY = y;
		}
		input = KN_NONE;
	}
	if (IsMidDragging) {
		if (!Keyboard->Down((KeyNumType)KN_MMOUSE)) {
			IsMidDragging = false;
		} else {
			int dx = x - MidDragAnchorX;
			int dy = y - MidDragAnchorY;
			if (dx != 0 || dy != 0) {
                                #ifdef USE_RENDER_BRIDGE
                                float zoom = Render_Get_World_Zoom();
                                int dx_lep = (static_cast<float>(dx) * ICON_LEPTON_W) / (ICON_PIXEL_W * zoom);
                                int dy_lep = (static_cast<float>(dy) * ICON_LEPTON_W) / (ICON_PIXEL_W * zoom);
#else
                                int dx_lep = (dx * ICON_LEPTON_W) / ICON_PIXEL_W;
                                int dy_lep = (dy * ICON_LEPTON_W) / ICON_PIXEL_W;
#endif
				/* Pixel_To_Lepton returns unsigned short — negative dx wraps to ~65000.
				** Do the signed conversion manually to preserve drag direction. */
				
				
				int cur_x = (int)Coord_X(TacticalCoord) - dx_lep;
				int cur_y = (int)Coord_Y(TacticalCoord) - dy_lep;
				int min_x = Cell_To_Lepton(MapCellX);
				int min_y = Cell_To_Lepton(MapCellY);
				int max_x = Cell_To_Lepton(MapCellX + MapCellWidth)  - TacLeptonWidth;
				int max_y = Cell_To_Lepton(MapCellY + MapCellHeight) - TacLeptonHeight;
				cur_x = Bound(cur_x, min_x, max_x);
				cur_y = Bound(cur_y, min_y, max_y);
				Set_Tactical_Position(XY_Coord(cur_x, cur_y));
				IsToRedraw = true;
				Flag_To_Redraw(false);
				MidDragAnchorX = x;
				MidDragAnchorY = y;
			}
		}
		HelpClass::AI(input, x, y);
		return;
	}

	/*
	**	If rubber band mode is in progress, then don't allow scrolling of the tactical map.
	*/
	if (!IsRubberBand /*&& !IsTentative*/) {

		/*
		**	Special check to not scroll within the special no-scroll regions.
		*/
		bool noscroll = false;

		if (!noscroll) {

			/*
			**	Verify that the mouse is over a scroll region (screen edge).
			*/
			if (Inertia || y == 0 || x == 0 || x == (sw-1) || y == (sh-1)) {

				if (y == 0 || x == 0 || x == (sw-1) || y == (sh-1)) {

					player_scrolled = true;

					/*
					**	Adjust the mouse coordinates to emphasize the
					**	cardinal directions over the diagonals.
					*/
					int altx = x;
					if (altx < 50) altx -= (50-altx)*2;
					altx = max(altx, 0);
					if (altx > (sw-50)) altx += (altx-(sw-50))*2;
					altx = min(altx, sw);
					if (altx > 50 && altx < (sw-50)) {
						altx += ((sw/2)-altx)/2;
					}

					int alty = y;
					if (alty < 50) alty -= (50-alty);
					alty = max(alty, 0);
					if (alty > (sh-50)) alty += (alty-(sh-50));
					alty = min(alty, sh);

					direction = (DirType)Desired_Facing256(sw/2, sh/2, altx, alty);
				}

				int control = Dir_Facing(direction);

				/*
				**	The mouse is over a scroll region so set the mouse shape accordingly if the map
				**	can be scrolled in the direction indicated.
				*/
				static int _rate[9] = {
					0x01C0,
					0x0180,
					0x0140,
					0x0100,
					0x00C0,
					0x0080,
					0x0040,
					0x0020,
					0x0010
				};

				int rate = 8 - Inertia;
				if (rate < Options.ScrollRate+1) {
					rate = Options.ScrollRate+1;
					Inertia = 8-rate;
				}

				if (Keyboard->Down(KN_RMOUSE)) {
					rate = Bound(rate+1, 4, (int)(sizeof(_rate)/sizeof(_rate[0]))-1);
				}

				int distance = _rate[rate]/2;

				if (!Scroll_Map(direction, distance, false)) {
					Override_Mouse_Shape((MouseType)(MOUSE_NO_N+control), false);
				} else {
					Override_Mouse_Shape((MouseType)(MOUSE_N+control), false);

					if (Keyboard->Down(KN_LMOUSE) || IsAutoScroll) {
						distance = _rate[rate];
						Scroll_Map(direction, distance, true);

						if (!Counter && player_scrolled) {
							Counter = SCROLL_DELAY;
							Inertia++;
						}
					}
				}
			}

			if (!player_scrolled) {
				if (!Counter) {
					Inertia--;
					if (Inertia < 0) Inertia++;
					Counter = SCROLL_DELAY;
				}
			}
		}
	}

	HelpClass::AI(input, x, y);
}


/***********************************************************************************************
 * ScrollClass::Set_Autoscroll -- Turns autoscrolling on or off.                               *
 *                                                                                             *
 *    This routine controls the autoscrolling setting. Autoscroll, when active, will cause the *
 *    map to scroll if the mouse is held over the scroll region. This is regardless of whether *
 *    any mouse button is held down or not.                                                    *
 *                                                                                             *
 * INPUT:   control  -- Should the autoscroll be turned on?                                    *
 *                      0  = turn off                                                          *
 *                      1  = turn on                                                           *
 *                      -1 = toggle current setting                                            *
 *                                                                                             *
 * OUTPUT:  Returns with the old setting of the autoscroll flag.                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   08/10/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
bool ScrollClass::Set_Autoscroll(int control)
{
	bool old = IsAutoScroll;

	switch (control) {
		case -1:
			IsAutoScroll = !IsAutoScroll;
			break;

		default:
			IsAutoScroll = control;
			break;
	}
	return(old);
}

