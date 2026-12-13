// OpenBFME. GPL-3.0.
//
// DrawablePhysics (lane LOCAL-25, #430): the drawable's presentation physics - calcPitchRoll and calcPhysicsXform (wheels, treads, four legs,
// ships and giant birds tilting with the terrain and bouncing on their suspension). CLIENT ONLY: it reads the object snapshot, the locomotor
// template and the client terrain sampler, steps on the client frame and writes only the drawable's presentation pose; it consumes no logic
// random and never reaches the simulation (tools/sim/sim_policy.json excludes it).
// The code moved here unchanged from Drawable.cpp (that file is a simulation-input file under tools/sim/sim_audit.py).

#include "GameClient/Drawable.h"
#include "Common/Audio/AudioRequests.h"
#include "Common/AsciiString.h"
#include "Common/Thing/ThingTemplate.h"
#include "GameClient/MapObjectDrawables.h"
#include "GameClient/RenderInterpolation.h"
#include "GameClient/StealthLook.h"
#include "GameLogic/ObjectTemplateInfo.h"
#include "GameEngineDevice/W3DDevice/GameClient/Drawable/Draw/W3DTreeDraw.h"
#include "GameEngineDevice/W3DDevice/GameClient/Drawable/Draw/W3DModelDrawVariants.h"
#include "Common/ModelState.h"
#include "GameLogic/SimMath.h"
#include "GameLogic/Locomotor.h"
#include "GameLogic/Object/ObjectGeometry.h"
#include "GameClient/DrawableManager.h"

#include <cmath>
#include <cstring>
#include <variant>

// ------------------------------------------------------------------------------------------------
// LOCAL-25: Client presentation physics (pitch, roll, suspension, bobbing)
// Retail RotWK 2.01:
//   - calcPitchRoll: RW 0x670570 (DONOR BFME2 0x00270276, Drawable_calcPitchRoll.cpp)
//   - calcPhysicsXform: RW 0x67BDC0 (DONOR BFME2 0x0027BA95, DrawableCalcPhysicsXform.cpp)
//   - applyPhysicsXform: RW 0x67BE90 (DONOR BFME2 0x0027BB65, DrawableApplyPhysicsXform.cpp)
//   - calcPhysicsXformWheels: RW 0x677026 (DONOR BFME2 0x00276CFB, DrawablePhysicsXformWheels.cpp)
//   - calcPhysicsXformTreads: RW 0x670B11 (DONOR BFME2 0x00270817, DrawablePhysicsXformTreads.cpp)
//   - calcPhysicsXformHugeFourLegs: RW 0x67B7AA (DONOR BFME2 0x0027B47F, DrawablePhysicsXformHugeFourLegs.cpp)
//   - calcPhysicsXformShip: RW 0x6732DC (DONOR BFME2 0x00272FB6, DrawablePhysicsXformShip.cpp)
//   - calcPhysicsXformGiantBird: RW 0x670E09 (DONOR BFME2 0x00270B0F)
// Stop S-7222: the entry points, the dispatcher, the step gate and the wheels field loads are checked in RotWK game.dat; the arithmetic inside
// the five bodies follows the BFME2 donor (INFERENCE that RotWK keeps it)
// ------------------------------------------------------------------------------------------------











// LOCAL-25: moved unchanged from Drawable.h
void DrawableLocoInfo::springStep(float &rate, float position, float stiffness, float damping)
{
	rate += (-stiffness * (position * (1.0f - damping))) + (-damping * rate);
}

// LOCAL-25: moved unchanged from DrawableManager::advance
void DrawableManager::advanceClientFrame(double elapsedMs)
{
	// LOCAL-25: RotWK's shared 30 Hz client frame counter (RW 0x6487D6 via GameClient::update RW 0x64849E); the presentation physics steps once per frame
	m_clientClockMs += elapsedMs;
	int clientTicks = 0;
	static constexpr double kClientTickMs = 1000.0 / 30.0;
	while (m_clientClockMs >= kClientTickMs - 1e-6 && clientTicks < 8)
	{
		m_clientClockMs -= kClientTickMs;
		++clientTicks;
		++m_clientFrame;
	}
	if (clientTicks >= 8 || m_clientClockMs < 0.0)
	{
		m_clientClockMs = 0.0; // clamp a stall
	}
}
