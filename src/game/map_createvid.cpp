#include "game/map.h"
#include "game/game_descriptor.h"
#include "gfx/graph.h"
#include "gfx/graph_core.h"
#include "gfx/picture_font.h"
#include "gfx/picture_makevid.h"
#include "platform/paths.h"
#include "util/myerror.h"
#include "video/vid_font.h"
#include "video/vid_hardware.h"
#include "video/vid_hardware_z.h"
#include "video/vid_light.h"
#include "video/vid_mesh.h"
#include "video/vid_software.h"
#include "video/vid_software16.h"

#include <SDL3/SDL.h>
#include <iterator>
#include <stdio.h>
#include <cstdio>
#include <cstring>
#include <stdlib.h>
#include <string.h>
#include <memory>
#include <vector>
#include <numeric>
#include <string_view>

static void FinishPNGParameters(VID& p_vid)
{
	if (p_vid.m_sprClass == 19) {
		p_vid.m_noDir = 256;
	}
	else if (std::accumulate(std::begin(p_vid.m_noAnimCadr), std::end(p_vid.m_noAnimCadr), 0) == 0) {
		p_vid.m_noAnimCadr[0] = 1;
		p_vid.m_aniDirCadrs[0] = 1;
	}
	p_vid.m_unk0x390 = 128 / p_vid.m_noDir;
}

// STUB: ALIEN 0x411b50
VID* MAP::CreateVid(RESOURCE* p_res, int p_idx)
{
	VID* vid = 0;
	STRING name;
	VID scratch;
	if (!p_res->ReadString(name)) {
		return 0;
	}
	scratch.m_dotFrameCount = 32000;
	long paramsPos = ftell(p_res->m_file);
	scratch.LoadParameters(p_res);
	if (!p_res->Good()) {
		return 0;
	}

	STRING fname;

	const bool mapObjTail = GameDesc->m_mapObjTrailingBytes && p_res->m_containerType == 0x2050414d;
	if (!p_res->ReadString(fname) || (!mapObjTail && !p_res->RequireEnd())) {
		return 0;
	}
	fname = fname.ToLower();
	const bool isPNG = std::string_view(fname.m_str).ends_with(".png");

	p_res->m_state = 2;
	fseek(p_res->m_file, paramsPos, SEEK_SET);

	int i;
	for (i = 0; i < m_noVid; ++i) {
		if (!VidExists(i)) {
			continue;
		}
		VID* other = m_vids[i];
		if (strcmp(other->m_fname, fname.m_str)) {
			continue;
		}
		if (isPNG && (scratch.m_sprClass == 19) != (other->m_sprClass == 19)) {
			continue;
		}
		if (scratch.m_sprClass == 8) {
			if (other->m_sprClass != 8) {
				continue;
			}
		}
		else if (other->m_sprClass == 8) {
			continue;
		}
		if (!(other->m_pixelFlag16 & 0x20) &&
			(other->m_colorSub != scratch.m_colorSub || other->m_colorAdd != scratch.m_colorAdd)) {
			continue;
		}
		if (!(other->m_pixelFlag16 & 0x20) && ((scratch.m_flag ^ other->m_flag) & 0x800)) {
			continue;
		}
		vid = other->CreateMirror();
		vid->m_idx = p_idx;
		vid->SetName(name.m_str);
		vid->SetFileName(fname.m_str);
		vid->LoadParameters(p_res);
		break;
	}
	if (i < m_noVid) {
		if (!p_res->Good()) {
			vid->ScalarDeletingDestructor(1);
			return nullptr;
		}
		if (isPNG)
			FinishPNGParameters(*vid);
		vid->SetLayer();
		return vid;
	}

	const bool isFont = strstr(
							fname.m_str,
							// STRING: ALIEN 0x482a68
							".fon"
						) ||
						strstr(
							fname.m_str,
							// STRING: ALIEN 0x482a60
							".ttf"
						);
	int isPicture = strstr(fname, ".tga") || strstr(fname, ".TGA") || strstr(fname, ".bmp") || strstr(fname, ".BMP") ||
					strstr(fname, ".jpg") || strstr(fname, ".JPG") || strstr(fname, ".jpeg") ||
					strstr(fname, ".JPEG") || strstr(fname, ".flc") || strstr(fname, ".FLC");
	int removeTemp = 0;

	RESOURCE vidFile;
	if (isPNG) {
		auto png = std::make_unique<VID_HARDWARE>();
		const int frameCount = (int) scratch.m_noDir *
							   std::accumulate(std::begin(scratch.m_noAnimCadr), std::end(scratch.m_noAnimCadr), 0);
		if (!png->LoadPNG(fname.m_str, frameCount, scratch.m_sprClass == 19)) {
			MYERROR::Log(::Error, "LOAD: PNG '%s': %s", fname.m_str, SDL_GetError());
			return nullptr;
		}
		vid = png.release();
	}
	else if (isFont) {
		vid = new VID_FONT;
		vid->m_dotFrameCount = 256;
	}
	else {
		if (isPicture) {
			PICTURE_MAKEVID* converter = scratch.m_sprClass == 19 ? new PICTURE_FONT : new PICTURE_MAKEVID;
			if (converter->Load(STRING(fname.m_str), STRING(empty_str), STRING(empty_str))) {
				MYERROR::Log(
					::Error,
					// STRING: ALIEN 0x482a28
					"LOAD::Can't open file %s",
					fname.m_str
				);
			}
			{

				STRING temp;
				FTempFile(
					&temp.m_str,
					// STRING: ALIEN 0x482a44
					"c:\\tmp",
					// STRING: ALIEN 0x482a4c
					"vid"
				);
				fname = temp;
				removeTemp = 1;
				converter->MakeVid(0, STRING(fname.m_str));
			}
			delete converter;
		}
		STRING dir;
		STRING resName(p_res->m_name);
		_strlwr(resName.m_str);
		if (strstr(
				resName,
				// STRING: ALIEN 0x482a20
				".map"
			) &&
			strstr(
				resName,
				// STRING: ALIEN 0x482a1c
				":\\"
			)) {
			STRING sub;
			fname.BeforeLast((char**) &sub, "\\");
			_strlwr(sub.m_str);
			STRING tmp;
			resName.BeforeLast((char**) &tmp, "\\");
			resName = tmp;
			resName.BeforeLast((char**) &dir, sub);
			resName = dir;
		}
		else {
			resName = empty_str;
		}
		STRING path = resName + fname;
		if (vidFile.OpenForRead(path, 0x20444956 /* 'VID ' */)) {
			MYERROR::Log(::Error, "LOAD::Can't open file %s", fname.m_str);
			// Remove the converted temporary before the early return.
			if (removeTemp) {
				Platform_Remove(fname.m_str);
			}
			return vid;
		}
		if (vidFile.GoBegin(0x44414548 /* 'HEAD' */)) {
			MYERROR::Log(
				::Error,
				// STRING: ALIEN 0x4829f4
				"!!!ERROR!!!VID '%s': Load() not HEAD ",
				fname.m_str
			);
			return 0;
		}
		if (vidFile.Remaining() < 10 || vidFile.ReadWords(&scratch.m_pixelFlag16, 2, 2)) {
			vidFile.Fail("truncated legacy VID HEAD");
			return 0;
		}

		if (scratch.m_pixelFlag16 & 0x1000) {
			if (GameDesc->m_objSchema == GAME_OBJ_ZS1) {
				if (removeTemp) {
					Platform_Remove(fname.m_str);
				}
				return 0;
			}
			vid = new VID_MESH;
		}
		else if (scratch.m_pixelFlag16 & 0x80) {
			vid = new VID_LIGHT;
		}
		else if (scratch.m_pixelFlag16 & 0x20) {
			if ((scratch.m_pixelFlag16 & 2) && (scratch.m_pixelFlag16 & 4)) {
				vid = new VID_HARDWARE_Z;
			}
			else {
				vid = new VID_HARDWARE;
			}
		}
		else if (scratch.m_sprClass == 8) {
			vid = new VID_SOFTWARE16;
		}
		else if (scratch.m_pixelFlag16 & 0x40) {
			vidFile.Fail("unsupported VID CADR schema (pixel flag 0x40); matching executable evidence required");
			if (removeTemp) {
				Platform_Remove(fname.m_str);
			}
			return 0;
		}
		else if ((scratch.m_pixelFlag16 & 8) && (((GRAPH_CORE*) Graph)->m_flags & 2)) {
			vid = new VID_SOFTWARE;
		}
		else {
			vid = new VID_SOFTWARE16;
		}
		vid->m_pixelFlag16 = scratch.m_pixelFlag16;
	}

	vid->m_idx = p_idx;
	vid->SetName(name.m_str);
	vid->SetFileName(fname.m_str);
	if (!isFont && !isPNG) {
		vidFile.ReadWords(&vid->m_defaultAniPeriod, 2, 2);
		vidFile.ReadWords(&vid->m_dotFrameCount, 2, 2);
		vidFile.ReadWords(&vid->m_unk0x2f6, 2, 2);
		vidFile.ReadWords(&vid->m_messageLineHeight, 2, 2);
	}
	vid->LoadParameters(p_res);
	if (!p_res->Good()) {
		vid->ScalarDeletingDestructor(1);
		return 0;
	}
	if (isPNG) {
		FinishPNGParameters(*vid);
		vid->SetLayer();
		return vid;
	}
	vid->Load(&vidFile);
	if (!isFont && !vidFile.Good()) {
		vid->ScalarDeletingDestructor(1);
		if (removeTemp) {
			Platform_Remove(fname.m_str);
		}
		return 0;
	}
	vidFile.Close();
	if (removeTemp) {
		Platform_Remove(fname.m_str);
	}
	vid->SetLayer();
	return vid;
}
