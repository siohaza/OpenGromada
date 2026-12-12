#ifndef GROMADA_SCENE_H
#define GROMADA_SCENE_H

#include <functional>
#include <string>

int GromadaSceneRun();

class MAP_STEAM;
bool GromadaPopulateMap(MAP_STEAM& p_map, const char* p_mapName);
int GromadaMapRun(MAP_STEAM& p_map, int p_frames);
int GromadaMapMain(const char* p_startMap);
void GromadaMapPrepareInput(MAP_STEAM& p_map);
void GromadaMapDrawOverlay(MAP_STEAM& p_map);
bool GromadaMapServiceActive();
int GromadaAudioSampleCount();
void GromadaAudioPlayCounts(int* p_sfx, int* p_wav);
void GromadaSoundPlaySfx(int p_sfx);
int GromadaAudioMusicPlayCount();
int GromadaAudioSamplePeak();
int GromadaAudioDisabled();
bool GromadaMapDesignMenuActive();
int GromadaMapServiceTextCount();
bool GromadaMapReachedLevel02();
bool GromadaMapReachedLevel03();
bool GromadaMapCompletedLevel02();
bool GromadaMapCompletedLevel03();
bool GromadaMapCompletedLevel04();
bool GromadaMapCompletedLevel05();
bool GromadaMapCompletedLevel10();
bool GromadaMapCompletedLevel06();
bool GromadaMapCompletedLevel08();
bool GromadaMapCompletedLevel11();
bool GromadaMapCompletedLevel12();
bool GromadaMapCompletedLevel13();
bool GromadaMapCompletedLevel14();
bool GromadaMapCompletedLevel15();
bool GromadaMapCompletedLevel16();
bool GromadaMapCompletedLevel17();
bool GromadaMapCompletedLevel18();
bool GromadaMapCompletedLevel19();
bool GromadaMapCompletedLevel27();
bool GromadaMapCompletedLevel30();
bool GromadaMapCompletedLevel09();
bool GromadaMapStillOnLevel02();
void GromadaGrantPlayerItem(int p_item);
bool GromadaMapPlayerPosition(int* p_x, int* p_y);
bool GromadaMapBlockedPoint(int p_x, int p_y);
bool GromadaMapObjectExists(int p_vid, int p_x, int p_y);
void GromadaMapSize(int* p_width, int* p_height);
bool GromadaPlayerAnimationFramesDiffer();
void GromadaMapSetInputInjector(std::function<void(const std::string&, int, int)> p_injector);

#endif
