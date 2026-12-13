// OpenBFME. GPL-3.0.
//
// DrawableLight (lane LOCAL-28, #331): the drawable's side of W3DLightDraw - the light module's flicker / pulse step and the bone position an
// AttachToBoneInAnotherModule light follows. CLIENT ONLY: it reads the drawable's draw frames and transform and writes only the client light pool
// (GameClient/ClientEffects.h) through W3DLightDraw; it consumes no random and never reaches the simulation (tools/sim/sim_policy.json excludes it).
// The code moved here unchanged from Drawable.cpp (that file is a simulation-input file under tools/sim/sim_audit.py).

#include "GameClient/Drawable.h"
#include "Common/AsciiString.h"
#include "GameEngineDevice/W3DDevice/GameClient/Drawable/Draw/W3DLightDraw.h"
#include "GameEngineDevice/W3DDevice/GameClient/Drawable/Draw/W3DModelDrawBones.h"
#include "GameLogic/SimMath.h"

// lane LOCAL-28: the light module's flicker / pulse, stepped by render time in seconds (RW 0x4CE930)
void Drawable::stepLightDraw(DrawEntry &e, double elapsedMs)
{
	e.lightDraw->stepFlicker((float)(elapsedMs * 0.001));
}

// Drawable::boneWorldPosition stays in Drawable.cpp (upstream merge 2026-12-13): the fork's is a wrapper over Drawable::boneTransform (RW 0x672B5B)
