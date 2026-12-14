// OpenBFME unit tests: Ennorath 1.9.8.10 stage 0 (docs/ennorath/ENNORATH_1.9.8.10_PLAN.md): its game.dat's profile and the INI fields 1.9.8.8 added,
// read under the profile (Common/ModEngineFeatures.h). Synthetic data (no retail files). GPL-3.0.

#include "doctest.h"
#include "ObjectTestUtil.h"

#include "Common/INI.h"
#include "Common/ModEngineFeatures.h"
#include "Common/Thing/KindOfTokens.h"
#include "GameLogic/AttributeModifiers.h"
#include "GameLogic/ExperienceLevels.h"

#include <string>
#include <type_traits>
#include <vector>

namespace
{
const char kEnnorath1987[] = "f222b925edf2a9553e574ad8445f2841";
const char kEnnorath19810[] = "e431182cb019e3cf5f98b7a2dfdebec5";

// every test leaves the process retail
struct Retail
{
	~Retail() { ModEngineFeatures::reset(); }
};

void activate1910()
{
	std::string error;
	REQUIRE_MESSAGE(ModEngineFeatures::activate({ kEnnorath19810 }, &error), error);
}

RawTokens tokens(std::initializer_list<const char *> list)
{
	RawTokens raw;
	for (const char *t : list)
	{
		raw.tokens.emplace_back(t);
	}
	return raw;
}

// one ExperienceLevel / ModifierList file through the block parser; "" or the INIException message
template <class Store>
std::string loadBlocks(Store &store, const std::string &file, const std::string &text)
{
	INIEnvironment env;
	if constexpr (std::is_same_v<Store, ExperienceLevelSystem>)
	{
		store.registerBlocks(env.blocks);
	}
	else
	{
		store.registerBlock(env.blocks);
	}
	INI ini(env);
	std::vector<std::uint8_t> bytes(text.begin(), text.end());
	try
	{
		ini.loadMemory(file, bytes, INI_LOAD_OVERWRITE);
	}
	catch (const INIException &e)
	{
		return e.message();
	}
	return "";
}
} // namespace

TEST_CASE("ennorath 1.9.8.10: its game.dat (md5 e431182c...) turns on the 1.9.8.7 features plus the six stage-0 field readers; S-5304 names the rest")
{
	Retail guard;
	std::string error;
	REQUIRE_MESSAGE(ModEngineFeatures::activate({ kEnnorath1987 }, &error), error);
	std::vector<std::string> expected = ModEngineFeatures::identityFeatures();
	ModEngineFeatures::reset();
	activate1910();
	CHECK(ModEngineFeatures::activeProfiles() == std::vector<std::string>{ "Ennorath 1.9.8.10 game.dat" });
	for (const char *f : { "mod-engine:ennorath.decommission-value", "mod-engine:ennorath.real-experience", "mod-engine:ennorath.experience-level-awards",
			 "mod-engine:ennorath.stackable-kindof", "mod-engine:ennorath.resource-production", "mod-engine:ennorath.stackable-modifiers" })
	{
		expected.push_back(f);
	}
	CHECK(ModEngineFeatures::identityFeatures() == expected);
	const std::vector<std::string> lines = ModEngineFeatures::stopLines();
	REQUIRE(lines.size() == 1);
	CHECK(lines[0].rfind("S-5304: Ennorath 1.9.8.10 game.dat: rebuilt: as Ennorath 1.9.8.7", 0) == 0);
	CHECK(lines[0].find("S-8037") != std::string::npos);
}

TEST_CASE("ennorath 1.9.8.10: KindOf STACKABLE_1 .. STACKABLE_10 is a stack group, no bit (PYSAGE 1.9.8.10 .wikisor 0x1270B96); retail reports the name")
{
	Retail guard;
	std::array<std::uint32_t, 7> mask{};
	std::string error;
	int group = 0;
	KindOfTokens::parse(tokens({ "INFANTRY", "STACKABLE_2" }), mask, error, &group);
	CHECK(error == "unknown KindOf name 'STACKABLE_2'"); // retail 2.01
	CHECK(group == 0);

	activate1910();
	auto run = [&](std::initializer_list<const char *> list, int start) {
		mask.fill(0);
		error.clear();
		group = start;
		KindOfTokens::parse(tokens(list), mask, error, &group);
	};
	run({ "INFANTRY", "STACKABLE_2" }, 0);
	CHECK(error.empty());
	CHECK(group == 2);
	const int infantry = KindOfTokens::indexOf("INFANTRY");
	CHECK((mask[(size_t)infantry >> 5] >> (infantry & 31) & 1u) == 1u);
	run({ "stackable_10" }, 0); // the prefix is compared case-insensitively (.wikisor 0x1270981)
	CHECK(error.empty());
	CHECK(group == 10);
	run({ "+STACKABLE_4" }, 7);
	CHECK(group == 4);
	run({ "-STACKABLE_4" }, 4);
	CHECK(group == 0);
	run({ "-STACKABLE_4" }, 5); // only the group it names
	CHECK(group == 5);
	run({ "INFANTRY" }, 3); // a line's first plain name clears the group as it clears the set (.wikisor 0x1270C84)
	CHECK(group == 0);
	run({ "+INFANTRY" }, 3); // a + / - line keeps it
	CHECK(group == 3);
	run({ "STACKABLE_3", "NONE" }, 0);
	CHECK(group == 0);
	run({ "STACKABLE_11" }, 0); // 1 .. 10 only: the rest goes to retail's callback, an unknown name
	CHECK(error == "unknown KindOf name 'STACKABLE_11'");
	CHECK(group == 0);
	run({ "STACKABLE_0" }, 0);
	CHECK(error == "unknown KindOf name 'STACKABLE_0'");
	run({ "INFANTRY", "+STACKABLE_2" }, 0); // a mix goes to retail's callback (.wikisor 0x1270CB0), which refuses the name
	CHECK_FALSE(error.empty());
	CHECK(group == 0);
}

TEST_CASE("ennorath 1.9.8.10: Object DecommissionValue is read only under the profile (.wikisor 0x1272240: INI::parseInt into ThingTemplate + 0x654)")
{
	Retail guard;
	const std::string text = "Object Fighters\n  KindOf = INFANTRY\n  DecommissionValue = 40\nEnd\n";
	{
		objtest::World w;
		CHECK(w.load(text).find("Unknown field 'DecommissionValue'") != std::string::npos);
	}
	activate1910();
	objtest::World w;
	const std::string err = w.load(text);
	REQUIRE_MESSAGE(err.empty(), err);
	const ThingTemplate *t = w.get("Fighters");
	REQUIRE(t != nullptr);
	const FieldValue *v = t->findField("DecommissionValue");
	REQUIRE(v != nullptr);
	REQUIRE(std::get_if<long long>(v) != nullptr);
	CHECK(*std::get_if<long long>(v) == 40);
}

TEST_CASE("ennorath 1.9.8.10: ExperienceLevel reads real experience and the three award fields under the profile (.wikisor 0x14ADC48)")
{
	Retail guard;
	const std::string text = "ExperienceLevel MenTroopsLevel1\n  TargetNames = A\n  RequiredExperience = 20\n  ExperienceAward = 3,5\n"
							 "  BountyAwardMul = 1.1\n  SkillPointsAward = 2\n  DecommissionAwardMul = 0.5\n  Rank = 1\nEnd\n"
							 "ExperienceLevel Plain\n  TargetNames = B\n  RequiredExperience = -4\n  ExperienceAward = 4.5\n  Rank = 1\nEnd\n";
	{
		ExperienceLevelSystem sys;
		ExperienceLevelSystem *previous = TheExperienceLevelSystem;
		TheExperienceLevelSystem = &sys;
		const std::string err = loadBlocks(sys, "Data\\INI\\ExperienceLevels.ini", text);
		TheExperienceLevelSystem = previous;
		CHECK(err.find("BountyAwardMul") != std::string::npos); // retail 2.01: no such field
	}
	activate1910();
	ExperienceLevelSystem sys;
	ExperienceLevelSystem *previous = TheExperienceLevelSystem;
	TheExperienceLevelSystem = &sys;
	const std::string err = loadBlocks(sys, "Data\\INI\\ExperienceLevels.ini", text);
	TheExperienceLevelSystem = previous;
	REQUIRE_MESSAGE(err.empty(), err);
	const ExperienceLevelTemplate *l = sys.findLevel("MenTroopsLevel1");
	REQUIRE(l != nullptr);
	CHECK(l->m_requiredExperienceReal == 20.0f);
	CHECK(l->m_experienceAwardReal == 3.5f); // ',' reads as '.' (.wikisor 0x1270B1D)
	CHECK(l->m_experienceAward == 3);        // the integer the retail readers still use (S-8037)
	CHECK(l->m_bountyAwardMul == 1.1f); // INI::scanReal of "1.1"
	CHECK(l->m_hasBountyAwardMul);
	CHECK(l->m_skillPointsAward == 2.0f);
	CHECK(l->m_hasSkillPointsAward);
	CHECK(l->m_decommissionAwardMul == 0.5f);
	const ExperienceLevelTemplate *p = sys.findLevel("Plain");
	REQUIRE(p != nullptr);
	CHECK(p->m_requiredExperienceReal == 0.0f); // not above 0 reads 0 (.wikisor 0x1270B47)
	CHECK(p->m_requiredExperience == 0);
	CHECK(p->m_experienceAwardReal == 4.5f);
	CHECK_FALSE(p->m_hasBountyAwardMul);
	CHECK(p->m_bountyAwardMul == 1.0f);
	CHECK(p->m_decommissionAwardMul == 1.0f);
}

TEST_CASE("ennorath 1.9.8.10: RESOURCE_PRODUCTION (28) and UNITS_PRODUCTION (29) are attribute modifiers only under the profile (.prodsp 0xF40008)")
{
	Retail guard;
	const std::string text = "ModifierList ErestorWisdomFarmModifier\n  Category = SPELL\n  Modifier = RESOURCE_PRODUCTION 130%\n"
							 "  Modifier = UNITS_PRODUCTION 80%\n  Duration = 0\nEnd\n";
	{
		AttributeModifierStore store;
		AttributeModifierStore *previous = TheAttributeModifierStore;
		TheAttributeModifierStore = &store;
		const std::string err = loadBlocks(store, "Data\\INI\\AttributeModifier.ini", text);
		TheAttributeModifierStore = previous;
		CHECK(err.find("Attribute 'RESOURCE_PRODUCTION' not found") != std::string::npos);
	}
	activate1910();
	AttributeModifierStore store;
	AttributeModifierStore *previous = TheAttributeModifierStore;
	TheAttributeModifierStore = &store;
	const std::string err = loadBlocks(store, "Data\\INI\\AttributeModifier.ini", text);
	TheAttributeModifierStore = previous;
	REQUIRE_MESSAGE(err.empty(), err);
	const ModifierListTemplate *l = store.find("ErestorWisdomFarmModifier");
	REQUIRE(l != nullptr);
	INIEnvironment env;
	INI scan(env);
	float v = 0.0f;
	REQUIRE(l->value(28, nullptr, v));
	CHECK(v == scan.scanPercentToReal("130%")); // the list's value is the parser's own percent reading
	REQUIRE(l->value(29, nullptr, v));
	CHECK(v == scan.scanPercentToReal("80%"));
}

TEST_CASE("ennorath 1.9.8.10: ModifierList IsStackable / MaxStacks are read only under the profile (.wikisor 0x1272920; MaxStacks not above 0 is 1)")
{
	Retail guard;
	const std::string text = "ModifierList EnnorathTestStackableArmor\n  Category = BUFF\n  Modifier = ARMOR 25%\n  Duration = 30000\n  IsStackable = Yes\n"
							 "  MaxStacks = 3\nEnd\n"
							 "ModifierList ZeroStacks\n  Category = BUFF\n  Modifier = ARMOR 25%\n  MaxStacks = 0\nEnd\n"
							 "ModifierList Plain\n  Category = BUFF\n  Modifier = ARMOR 25%\nEnd\n";
	{
		AttributeModifierStore store;
		AttributeModifierStore *previous = TheAttributeModifierStore;
		TheAttributeModifierStore = &store;
		const std::string err = loadBlocks(store, "Data\\INI\\AttributeModifier.ini", text);
		TheAttributeModifierStore = previous;
		CHECK(err.find("Unknown field 'IsStackable'") != std::string::npos);
	}
	activate1910();
	AttributeModifierStore store;
	AttributeModifierStore *previous = TheAttributeModifierStore;
	TheAttributeModifierStore = &store;
	const std::string err = loadBlocks(store, "Data\\INI\\AttributeModifier.ini", text);
	TheAttributeModifierStore = previous;
	REQUIRE_MESSAGE(err.empty(), err);
	const ModifierListTemplate *a = store.find("EnnorathTestStackableArmor");
	const ModifierListTemplate *z = store.find("ZeroStacks");
	const ModifierListTemplate *p = store.find("Plain");
	REQUIRE(a != nullptr);
	REQUIRE(z != nullptr);
	REQUIRE(p != nullptr);
	CHECK(a->m_isStackable);
	CHECK(a->m_maxStacks == 3);
	CHECK(z->m_maxStacks == 1);
	CHECK_FALSE(p->m_isStackable);
	CHECK(p->m_maxStacks == 1);
}
