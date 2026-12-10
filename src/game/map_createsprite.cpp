#include "game/map.h"
#include "game/builded_terrain.h"
#include "game/game_descriptor.h"
#include "game/man.h"
#include "game/region.h"
#include "game/unit.h"
#include "sprite/cannon.h"
#include "sprite/frame.h"
#include "sprite/linker.h"
#include "sprite/plane.h"
#include "sprite/primitive.h"
#include "sprite/sprite.h"
#include "sprite/stext.h"
#include "util/myerror.h"
#include "video/vid.h"

#include <algorithm>

// FUNCTION: ALIEN 0x40e870
SPRITE* MAP::CreateSprite(VID* p_vid, float p_x, float p_y, float p_z, ANGLE p_dir, SPRITE* p_parent)
{
	if (!p_vid) {
		return 0;
	}
	VID* vid = p_vid;
	if (p_vid->m_unk0x47c & 0x10) {
		vid = REGION::ConvertVid(p_vid, p_x, p_y, p_z);
	}

	SPRITE* sprite;

	switch (vid->m_sprClass) {
	case 5: // B_CANNON
		sprite = new CANNON(vid, p_x, p_y, p_z, p_dir, p_parent);
		break;
	case 9: // B_SPRITE
		sprite = new SPRITE(vid, p_x, p_y, p_z, p_dir, p_parent);
		break;
	case 2: // B_UNIT
		sprite = new UNIT(vid, p_x, p_y, p_z, p_dir, p_parent);
		break;
	case 4: // B_AVIA
		sprite = new PLANE(vid, p_x, p_y, p_z, p_dir, p_parent);
		break;
	case 10: // B_FRAME
		sprite = new FRAME(vid, p_x, p_y, p_z, p_dir, p_parent);
		break;
	case 12: // B_LINKER
		sprite = new LINKER(vid, p_x, p_y, p_z, p_dir, p_parent);
		break;
	case 19: // B_TEXT
		sprite = new STEXT(vid, p_x, p_y, p_z, p_dir, p_parent);
		break;
	case 6: // B_PRIMITIVE
		sprite = new PRIMITIVE(vid, p_x, p_y, p_z, p_dir, p_parent);
		break;
	case 23: // B_REGION
		sprite = new REGION(vid, p_x, p_y, p_z, p_dir, p_parent);
		break;
	case 7: // B_PLAYER__
		sprite = new MAN(vid, p_x, p_y, p_z, p_dir, p_parent);
		break;
	case 8: // B_UNK_MB_OBJ__
		sprite = new BUILDED_TERRAIN(vid, p_x, p_y, p_z, p_dir, p_parent);
		break;
	default:
		if (::Error) {
			MYERROR::Error(
				::Error,
				"MAP",
				3,
				// STRING: ALIEN 0x4828b0
				"sprite - Behave is invalidate",
				vid->m_sprClass
			);
		}
		return 0;
	}

	if (!(m_flag & 0x21) && sprite) {
		int fn = sprite->m_vid->m_unk0x408[14];
		if (fn >= 0) {
			ScriptRun(fn, sprite, 0, 0);
		}
	}
	return sprite;
}
