/*
 * This file is part of the CMaNGOS Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#include "PlayerbotBossAI.h"
#include "../Base/PlayerbotClassAI.h"

#include "Entities/Creature.h"
#include "Entities/Player.h"
#include "Groups/Group.h"
#include "Grids/Cell.h"
#include "Grids/CellImpl.h"
#include "Grids/GridNotifiers.h"
#include "Grids/GridNotifiersImpl.h"
#include "Maps/Map.h"
#include "MotionGenerators/MotionMaster.h"

PlayerbotBossAIRegistry& PlayerbotBossAIRegistry::instance()
{
    static PlayerbotBossAIRegistry registry;
    return registry;
}

void PlayerbotBossAIRegistry::Register(PlayerbotBossAI* script)
{
    if (!script)
        return;

    const uint32 entry = script->GetBossEntry();
    if (m_scripts.find(entry) != m_scripts.end())
    {
        sLog.outError("[PlayerbotBossAI]: duplicate script for creature entry %u (%s), keeping the first one",
                      entry, script->GetBossName());
        delete script;
        return;
    }

    m_scripts[entry] = script;
}

PlayerbotBossAI* PlayerbotBossAIRegistry::Find(uint32 creatureEntry) const
{
    auto itr = m_scripts.find(creatureEntry);
    return (itr == m_scripts.end()) ? nullptr : itr->second;
}

// ---------------------------------------------------------------------------------------------
// Queries
// ---------------------------------------------------------------------------------------------

bool PlayerbotBossContext::BotHasAura(uint32 spellId) const
{
    return spellId && bot.HasAura(spellId);
}

bool PlayerbotBossContext::BossHasAura(uint32 spellId) const
{
    return boss && spellId && boss->HasAura(spellId);
}

uint32 PlayerbotBossContext::BossHealthPercent() const
{
    if (!boss || !boss->GetMaxHealth())
        return 0;

    return uint32(boss->GetHealth() * 100 / boss->GetMaxHealth());
}

float PlayerbotBossContext::DistanceToBoss() const
{
    if (!boss)
        return 0.0f;

    return bot.GetDistance(boss, true, DIST_CALC_COMBAT_REACH);
}

bool PlayerbotBossContext::IsMelee() const
{
    return ai.GetCombatStyle() == PlayerbotAI::COMBAT_MELEE;
}

bool PlayerbotBossContext::IsHealer() const
{
    return ai.IsHealer();
}

bool PlayerbotBossContext::IsTank() const
{
    return ai.IsTank();
}

bool PlayerbotBossContext::IsCaster() const
{
    return !IsHealer() && bot.GetPowerType() == POWER_MANA && ai.GetCombatStyle() == PlayerbotAI::COMBAT_RANGED;
}

Creature* PlayerbotBossContext::FindCreature(uint32 creatureEntry, float range) const
{
    if (!creatureEntry)
        return nullptr;

    Creature* found = nullptr;
    MaNGOS::NearestCreatureEntryWithLiveStateInObjectRangeCheck check(bot, creatureEntry, true, false, range, true);
    MaNGOS::CreatureLastSearcher<MaNGOS::NearestCreatureEntryWithLiveStateInObjectRangeCheck> searcher(found, check);
    Cell::VisitGridObjects(&bot, searcher, range);

    return found;
}

bool PlayerbotBossContext::AnyGroupMemberHasAura(uint32 spellId) const
{
    if (!spellId)
        return false;

    if (!bot.GetGroup())
        return bot.HasAura(spellId);

    for (GroupReference* ref = bot.GetGroup()->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->getSource();
        if (member && member->IsAlive() && member->HasAura(spellId))
            return true;
    }

    return false;
}

// ---------------------------------------------------------------------------------------------
// Reactions
// ---------------------------------------------------------------------------------------------

/**
 * Move to a point, giving up when the destination is not reachable.
 */
static bool MoveBotTo(Player& bot, float x, float y, float z)
{
    if (bot.hasUnitState(UNIT_STAT_CAN_NOT_MOVE) || bot.IsTaxiFlying())
        return false;

    if (!bot.GetMap()->GetHeightInRange(x, y, z))
        return false;

    // Refuse to path through a wall
    float testZ = z + 0.5f;
    if (bot.GetMap()->GetHitPosition(bot.GetPositionX(), bot.GetPositionY(), bot.GetPositionZ() + 0.5f, x, y, testZ, -0.1f))
    {
        z = testZ;
        if (!bot.GetMap()->GetHeightInRange(x, y, z))
            return false;
    }

    bot.GetMotionMaster()->MovePoint(0, x, y, z);
    return true;
}

bool PlayerbotBossContext::RunFromAllies(float minDistance)
{
    if (!bot.GetGroup())
        return false;

    if (bot.hasUnitState(UNIT_STAT_CAN_NOT_MOVE))
        return false;

    // Average direction of everyone standing too close, so the bot runs away from the clump rather
    // than away from a single member and straight into another.
    float sumX = 0.0f, sumY = 0.0f;
    uint32 crowding = 0;

    for (GroupReference* ref = bot.GetGroup()->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->getSource();
        if (!member || member == &bot || !member->IsAlive() || !member->IsInMap(&bot))
            continue;

        if (bot.GetDistance(member, true, DIST_CALC_COMBAT_REACH) >= minDistance)
            continue;

        sumX += member->GetPositionX();
        sumY += member->GetPositionY();
        ++crowding;
    }

    if (!crowding)
        return false;   // already clear of everyone

    const float centreX = sumX / crowding;
    const float centreY = sumY / crowding;

    // Direction pointing from the clump towards the bot
    float angle = atan2(bot.GetPositionY() - centreY, bot.GetPositionX() - centreX);
    if (bot.GetDistance2d(centreX, centreY) < 0.5f)
        angle = frand(0, 2 * M_PI_F);   // standing exactly on top of them, any direction will do

    ai.InterruptCurrentCastingSpell();

    // Try the direct line away first, then fan out when it is blocked
    static const float fan[5] = { 0.0f, M_PI_F / 6, -M_PI_F / 6, M_PI_F / 3, -M_PI_F / 3 };
    for (float offset : fan)
    {
        const float tryAngle = angle + offset;
        float x = bot.GetPositionX() + minDistance * cos(tryAngle);
        float y = bot.GetPositionY() + minDistance * sin(tryAngle);
        float z = bot.GetPositionZ();

        if (MoveBotTo(bot, x, y, z))
            return true;
    }

    return false;
}

bool PlayerbotBossContext::RunFromCreature(Creature* creature, float distance)
{
    if (!creature)
        return false;

    const float current = bot.GetDistance(creature, true, DIST_CALC_COMBAT_REACH);
    if (current >= distance)
        return false;   // already far enough

    if (bot.hasUnitState(UNIT_STAT_CAN_NOT_MOVE))
        return false;

    ai.InterruptCurrentCastingSpell();

    const float angle = creature->GetAngle(&bot);
    const float needed = distance - current + 1.0f;

    static const float fan[5] = { 0.0f, M_PI_F / 6, -M_PI_F / 6, M_PI_F / 3, -M_PI_F / 3 };
    for (float offset : fan)
    {
        const float tryAngle = angle + offset;
        float x = bot.GetPositionX() + needed * cos(tryAngle);
        float y = bot.GetPositionY() + needed * sin(tryAngle);
        float z = bot.GetPositionZ();

        if (MoveBotTo(bot, x, y, z))
            return true;
    }

    return false;
}

bool PlayerbotBossContext::RunFromBoss(float distance)
{
    return RunFromCreature(boss, distance);
}

bool PlayerbotBossContext::MoveOutOfGroundEffect(uint32 spellId)
{
    if (!spellId || !bot.HasAura(spellId))
        return false;

    PlayerbotClassAI* classAI = ai.GetClassAI();
    if (!classAI)
        return false;

    return classAI->FleeFromAoEIfCan(spellId, boss);
}

bool PlayerbotBossContext::StopCasting()
{
    if (!bot.IsNonMeleeSpellCasted(true))
        return false;

    ai.InterruptCurrentCastingSpell();
    return true;
}

bool PlayerbotBossContext::StopEverything()
{
    bool acted = StopCasting();

    if (bot.GetVictim())
    {
        bot.AttackStop();
        acted = true;
    }

    return acted;
}

bool PlayerbotBossContext::SwitchTargetTo(uint32 creatureEntry, float range)
{
    Creature* wanted = FindCreature(creatureEntry, range);
    if (!wanted || !wanted->IsAlive())
        return false;

    if (ai.GetCurrentTarget() == wanted)
        return false;   // already on it

    ai.Attack(wanted);
    return true;
}

bool PlayerbotBossContext::AvoidTarget(uint32 creatureEntry)
{
    Unit* current = ai.GetCurrentTarget();
    if (!current || current->GetTypeId() != TYPEID_UNIT || current->GetEntry() != creatureEntry)
        return false;

    bot.AttackStop();
    ai.InterruptCurrentCastingSpell();
    return true;
}

void PlayerbotBossContext::Announce(char const* what) const
{
    if (what)
        ai.TellMaster(what);
}
