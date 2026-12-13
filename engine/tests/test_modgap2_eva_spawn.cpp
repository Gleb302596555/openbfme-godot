// Both editions: RotWK 2.01 and BFME2 1.06.
#include "doctest.h"
#include "CombatTestUtil.h"

#include "Common/GameEdition.h"
#include "Common/INI.h"
#include "Common/StateHash.h"
#include "Common/XferLoad.h"
#include "Common/XferSave.h"
#include "GameClient/EvaAnnounceClientCreate.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Module/SpawnUnitBehavior.h"
#include "GameLogic/Object/Object.h"

namespace
{
} // namespace

// The SpawnUnitBehavior case of this file left with the fork's port at the upstream merge of 2026-12-13: upstream's port of the class
// (its update RW 0x8BC9B0 with the five-frame sleep) replaced it, and test_spawn_unit_behavior.cpp covers its gates, SpawnOnce and snapshot.

TEST_CASE("modgap2 eva: EvaAnnounceClientCreate first-sight and state xfer (both editions: RW 0x8CDED6 / BFME2 0x4C9A51)")
{
	for (GameEdition edition : { GameEdition::RotWK201, GameEdition::BFME2_106 })
	{
		CAPTURE(gameEditionName(edition));

		EvaAnnounceClientCreateModuleData data;
		data.enemy = 10;
		data.ally = 20;
		data.owner = 30;
		data.delay = 100;
		data.firstSight = true;
		data.onlyVisible = false;

		EvaAnnounceClientCreate eva(nullptr, &data);
		eva.onBuildCompleteAt(0);

		// Frame before due -> returns -1
		bool sight = false;
		CHECK(eva.update(10, false, true, false, 0, sight, false) == -1);
		CHECK(sight == false);

		// Frame after due -> returns event and sets sight
		int event = eva.update(200, false, true, false, 0, sight, false);
		CHECK(event == 10); // enemy
		CHECK(sight == true);

		// If already sighted, first-sight event does not trigger
		eva.restoreLoaded(true, 50);
		event = eva.update(100, false, true, false, 0, sight, true);
		CHECK(event == -1);
		CHECK(sight == false);

		// xfer roundtrip
		eva.restoreLoaded(true, 77);
		XferSave save;
		eva.xfer(save);
		CHECK_FALSE(save.data().empty());

		EvaAnnounceClientCreate restored(nullptr, &data);
		XferLoad load(save.data().data(), save.data().size());
		restored.xfer(load);
		CHECK(restored.started() == true);
		CHECK(restored.due() == 77);
	}
}

