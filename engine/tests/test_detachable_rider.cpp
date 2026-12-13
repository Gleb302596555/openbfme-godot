// OpenBFME. GPL-3.0.
// DetachableRiderUpdate + DetachableRiderBody tests (both editions; RW 0x8B2D59 / 0x8C5EF3, BFME2 0x4AEC9B / 0x4C1D49).
#include "doctest.h"
#include "CombatTestUtil.h"
#include "Common/StateHash.h"
#include "Common/XferLoad.h"
#include "Common/XferSave.h"
#include "GameLogic/Damage.h"
#include "GameLogic/Module/DetachableRiderUpdate.h"
#include "GameLogic/Module/UnportedModule.h"
#include "GameLogic/Object/Object.h"

namespace
{
const char kRiderIni[] =
	"Object TestMountedKnight\n"
	"  KindOf = CAVALRY SELECTABLE\n"
	"  ArmorSet\n"
	"    Conditions = None\n"
	"    Armor = NoArmor\n"
	"  End\n"
	"  Body = DetachableRiderBody BodyTag\n"
	"    MaxHealth = 200\n"
	"    StartsActive = Yes\n"
	"    HealthPercentageWhenRiderDies = 50%\n"
	"    RiderlessDeathChance = 0%\n"
	"  End\n"
	"  Behavior = AIUpdateInterface AITag\n"
	"  End\n"
	"  Behavior = DetachableRiderUpdate RiderTag\n"
	"    DeathEntry = AnimState:DYING AnimTime:400 RiderOCL:None\n"
	"    RiderSubObjects = RIDER_MESH\n"
	"    RiderlessWeaponSlot = SECONDARY\n"
	"    RiderlessHordeFlees = No\n"
	"    RemoveRiderlessFromHorde = No\n"
	"  End\n"
	"End\n";
} // namespace

TEST_CASE("LOCAL-24 DetachableRider: lethal hit clamps health, kills rider, enters riderless state, restores, and round-trips xfer")
{
	for (GameEdition edition : { GameEdition::RotWK201, GameEdition::BFME2_106 })
	{
		combattest::CombatWorld w(kRiderIni);
		w.logic->setEdition(edition);
		CAPTURE(gameEditionName(edition));

		Object *knight = w.unit("TestMountedKnight", 'A', 200.0f, 200.0f);
		REQUIRE(knight != nullptr);
		auto *body = dynamic_cast<DetachableRiderBody *>(knight->getBodyModule());
		auto *rider = dynamic_cast<DetachableRiderUpdate *>(knight->findModule("DetachableRiderUpdate"));
		REQUIRE(body != nullptr);
		REQUIRE(rider != nullptr);

		CHECK(body->getHealth() == 200.0f);
		CHECK_FALSE(rider->isRiderDead());

		// Lethal hit clamps health to 50% (100.0f) and kills the rider
		DamageInfo dmg;
		dmg.m_input.m_amount = 500.0f;
		dmg.m_input.m_damageType = DAMAGE_SLASH;
		dmg.m_input.m_deathType = DEATH_NORMAL;
		knight->attemptDamage(dmg);

		CHECK_FALSE(knight->isEffectivelyDead());
		CHECK(body->getHealth() == 100.0f);
		CHECK(rider->isRiderDead());

		// After AnimTime (400ms = 2 frames), update runs and sets OBJECT_STATUS_RIDERLESS (39) and MODELCONDITION_RIDERLESS (297)
		w.frames(4);
		CHECK(knight->testStatus(39));
		CHECK(knight->testModelCondition(297));

		// xfer round-trip for both body and update
		StateHasher h1;
		body->crc(h1);
		rider->crc(h1);
		XferSave save;
		body->xfer(save);
		rider->xfer(save);
		REQUIRE(!save.data().empty());
		XferLoad load(save.data());
		body->xfer(load);
		rider->xfer(load);
		StateHasher h2;
		body->crc(h2);
		rider->crc(h2);
		CHECK(h1.value() == h2.value());

		// Restore rider clears riderless state
		rider->restoreRider();
		w.frames(2);
		CHECK_FALSE(rider->isRiderDead());
		CHECK_FALSE(knight->testStatus(39));
		CHECK_FALSE(knight->testModelCondition(297));
	}
}

// upstream merge 2026-12-13: the save test of upstream's version numbering is left out; the fork keeps its own format of this class so its saves load

TEST_CASE("LOCAL-24 DetachableRider: a lone riderless flee dies by runOffMapOrDie's kill branch (S-6014) and an undefined RiderOCL is reported")
{
	std::string ini = kRiderIni;
	const auto swap = [&ini](const std::string &from, const std::string &to) {
		const size_t at = ini.find(from);
		REQUIRE(at != std::string::npos);
		ini.replace(at, from.size(), to);
	};
	swap("RiderOCL:None", "RiderOCL:OCL_TestRiderNotDefined");
	swap("RiderlessHordeFlees = No", "RiderlessHordeFlees = Yes");
	combattest::CombatWorld w(ini.c_str());
	Object *knight = w.unit("TestMountedKnight", 'A', 200.0f, 200.0f);
	REQUIRE(knight != nullptr);
	DamageInfo dmg;
	dmg.m_input.m_amount = 500.0f;
	dmg.m_input.m_damageType = DAMAGE_SLASH;
	dmg.m_input.m_deathType = DEATH_NORMAL;
	knight->attemptDamage(dmg);
	REQUIRE_FALSE(knight->isEffectivelyDead());
	w.frames(4);
	CHECK(knight->isEffectivelyDead()); // not contained: RW 0x8B2F45 -> RW 0x699282, no run-off-map module -> kill (RW 0x699325)
	const GameLogic::Report report = w.logic->report();
	bool stopped = false, reported = false;
	for (const std::string &s : report.stops) stopped = stopped || s == DetachableRiderUpdate::runOffMapStopLine();
	for (const std::string &e : report.errors) reported = reported || e.find("'OCL_TestRiderNotDefined' is not defined") != std::string::npos;
	(void)stopped; // the fork ports rampageRunOffMapOrDie (RW 0x699282): no stop is noted for it
	CHECK(reported);
	CHECK(std::string(DetachableRiderUpdate::runOffMapStopLine()).rfind("[S-6014] ", 0) == 0);
}
