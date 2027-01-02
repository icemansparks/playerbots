
#include "playerbot/playerbot.h"
#include "PartyMemberWithoutAuraValue.h"

#include "playerbot/ServerFacade.h"
using namespace ai;

extern std::vector<std::string> split(const std::string &s, char delim);

// The core refuses a buff when the bot's rank is too far above the target's level and no downrank applies
// (SelectAuraRankForLevel returns null). Such a unit must not stay the picked target, or it blocks everyone behind it.
// The aura list can hold different spells (Paladin blessings), so a unit is skipped only when none of the known ones fits.
static std::vector<const SpellEntry*> AuraSpells(PlayerbotAI* ai, const std::vector<std::string>& auras)
{
    std::vector<const SpellEntry*> spells;
    for (const std::string& aura : auras)
    {
        const uint32 spellId = ai->GetAiObjectContext()->GetValue<uint32>("spell id", aura)->Get();
        const SpellEntry* spell = spellId ? sSpellTemplate.LookupEntry<SpellEntry>(spellId) : nullptr;
        if (spell) // a spell the bot does not know cannot be cast, so it takes no part in the check
            spells.push_back(spell);
    }
    return spells;
}

static bool CanReceiveAnyRank(const std::vector<const SpellEntry*>& spells, Unit* unit)
{
    if (spells.empty())
        return true;

    for (const SpellEntry* spell : spells)
    {
        if (spell->HasAttribute(SPELL_ATTR_EX2_ALLOW_LOW_LEVEL_BUFF) || sSpellMgr.SelectAuraRankForLevel(spell, unit->GetLevel()))
            return true;
    }

    return false;
}

class PlayerWithoutAuraPredicate : public FindPlayerPredicate, public PlayerbotAIAware
{
public:
    PlayerWithoutAuraPredicate(PlayerbotAI* ai, std::string aura) :
        PlayerbotAIAware(ai), FindPlayerPredicate(), auras(split(aura, ',')), spells(AuraSpells(ai, auras)) {}

public:
    virtual bool Check(Unit* unit) override
    {
        Pet* pet = dynamic_cast<Pet*>(unit);
        if (pet && (pet->getPetType() == MINI_PET || pet->getPetType() == SUMMON_PET))
            return false;

        if (!sServerFacade.IsAlive(unit)) return false;
        if (!CanReceiveAnyRank(spells, unit)) return false;

        for (std::vector<std::string>::iterator i = auras.begin(); i != auras.end(); ++i)
        {
#ifdef MANGOSBOT_ZERO
            // Ignore mana buff spells for non mana users
            if (*i == "arcane intellect" || *i == "arcane brilliance" || *i == "divine spirit" || *i == "prayer of spirit")
            {
                if (unit->GetPowerType() != POWER_MANA)
                {
                    return false;
                }
            }
#endif

            if (ai->HasAura(*i, unit))
                return false;
        }

        return true;
    }

private:
    std::vector<std::string> auras;
    std::vector<const SpellEntry*> spells;
};

ObjectGuid FriendlyUnitWithoutAuraValue::Calculate()
{
    bool ignoreTank = false;
    std::string auras = qualifier;
    
    size_t paramPos = qualifier.find("-");
    if (paramPos != std::string::npos)
    {
        auras = qualifier.substr(0, paramPos);
        ignoreTank = std::stoi(qualifier.substr(paramPos + 1, paramPos + 2));
    }

    PlayerWithoutAuraPredicate predicate(ai, auras);
    Unit* target = FindPartyMember(predicate, false, ignoreTank);
    return target ? target->GetObjectGuid() : ObjectGuid();
}

ObjectGuid PartyMemberWithoutAuraValue::Calculate()
{
    bool ignoreTank = false;
    std::string auras = qualifier;

    size_t paramPos = qualifier.find("-");
    if (paramPos != std::string::npos)
    {
        auras = qualifier.substr(0, paramPos);
        ignoreTank = std::stoi(qualifier.substr(paramPos + 1, paramPos + 2));
    }

	PlayerWithoutAuraPredicate predicate(ai, auras);
    Unit* target = FindPartyMember(predicate, true, ignoreTank);
    return target ? target->GetObjectGuid() : ObjectGuid();
}

class PlayerWithoutMyAuraPredicate : public FindPlayerPredicate, public PlayerbotAIAware
{
public:
    PlayerWithoutMyAuraPredicate(PlayerbotAI* ai, std::string aura) :
        PlayerbotAIAware(ai), FindPlayerPredicate(), auras(split(aura, ',')), spells(AuraSpells(ai, auras)) {}

public:
    virtual bool Check(Unit* unit) override
    {
        Pet* pet = dynamic_cast<Pet*>(unit);
        if (pet && (pet->getPetType() == MINI_PET || pet->getPetType() == SUMMON_PET))
            return false;

        if (!sServerFacade.IsAlive(unit)) return false;
        if (sServerFacade.GetDistance2d(unit, ai->GetBot()) > 30.0f) return false;
        if (!CanReceiveAnyRank(spells, unit)) return false;

        for (std::vector<std::string>::iterator i = auras.begin(); i != auras.end(); ++i)
        {
            if (ai->HasMyAura(*i, unit))
                return false;
        }

        return true;
    }

private:
    std::vector<std::string> auras;
    std::vector<const SpellEntry*> spells;
};

ObjectGuid PartyMemberWithoutMyAuraValue::Calculate()
{
    bool ignoreTank = false;
    std::string auras = qualifier;

    size_t paramPos = qualifier.find("-");
    if (paramPos != std::string::npos)
    {
        auras = qualifier.substr(0, paramPos);
        ignoreTank = std::stoi(qualifier.substr(paramPos + 1, paramPos + 2));
    }

    PlayerWithoutMyAuraPredicate predicate(ai, auras);
    Unit* target = FindPartyMember(predicate, false, ignoreTank);
    return target ? target->GetObjectGuid() : ObjectGuid();
}

class TankWithoutAuraPredicate : public FindPlayerPredicate, public PlayerbotAIAware
{
public:
    TankWithoutAuraPredicate(PlayerbotAI* ai, std::string aura) :
        PlayerbotAIAware(ai), FindPlayerPredicate(), auras(split(aura, ',')), spells(AuraSpells(ai, auras)) {}

public:
    virtual bool Check(Unit* unit) override
    {
        if (unit && unit->IsPlayer() && sServerFacade.IsAlive(unit) && CanReceiveAnyRank(spells, unit))
        {
            if (ai->IsTank((Player*)unit))
            {
                bool missingAura = false;
                for (std::vector<std::string>::iterator i = auras.begin(); i != auras.end(); ++i)
                {
                    if (!ai->HasAura(*i, unit))
                    {
                        missingAura = true;
                        break;
                    }
                }

                return missingAura;
            }
        }

        return false;
    }

private:
    std::vector<std::string> auras;
    std::vector<const SpellEntry*> spells;
};

ObjectGuid PartyTankWithoutAuraValue::Calculate()
{
    TankWithoutAuraPredicate predicate(ai, qualifier);
    Unit* target = FindPartyMember(predicate);
    return target ? target->GetObjectGuid() : ObjectGuid();
}
