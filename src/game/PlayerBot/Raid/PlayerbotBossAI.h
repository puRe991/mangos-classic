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

#ifndef _PLAYERBOTBOSSAI_H
#define _PLAYERBOTBOSSAI_H

#include "Common.h"
#include "../Base/PlayerbotAI.h"

#include <map>

class Creature;
class Player;

/**
 * Context handed to a boss script on every combat tick.
 *
 * It carries the bot, its AI and the boss creature, plus the movement and combat primitives the
 * scripts need. Keeping the primitives here lets every boss file stay a readable list of
 * "when the boss does X, react with Y" instead of repeating positioning maths.
 */
struct PlayerbotBossContext
{
    PlayerbotAI& ai;
    Player&      bot;
    Creature*    boss;

    PlayerbotBossContext(PlayerbotAI& botAI, Player& botPlayer, Creature* bossCreature)
        : ai(botAI), bot(botPlayer), boss(bossCreature) {}

    // --- queries -------------------------------------------------------------------------------
    bool BotHasAura(uint32 spellId) const;
    bool BossHasAura(uint32 spellId) const;
    // Health of the boss in percent, 0 when there is no boss
    uint32 BossHealthPercent() const;
    float DistanceToBoss() const;
    // True when this bot fights in melee range (its class AI put it in melee mode)
    bool IsMelee() const;
    bool IsHealer() const;
    bool IsTank() const;
    // Uses mana to deal damage: everything that gets punished by mana burns and magic reflection
    bool IsCaster() const;
    // Closest living creature of that entry, or nullptr
    Creature* FindCreature(uint32 creatureEntry, float range = 60.0f) const;
    // Is any group member carrying that aura
    bool AnyGroupMemberHasAura(uint32 spellId) const;

    // --- reactions -----------------------------------------------------------------------------
    // Run until at least minDistance separates the bot from every other group member.
    // This is the reaction to anything that detonates on a player and hurts everyone nearby.
    bool RunFromAllies(float minDistance);
    // Put at least distance between the bot and the boss.
    bool RunFromBoss(float distance);
    // Put at least distance between the bot and a specific creature.
    bool RunFromCreature(Creature* creature, float distance);
    // Move out of a hostile ground effect the bot is currently standing in.
    bool MoveOutOfGroundEffect(uint32 spellId);
    // Stop casting. Melee swings continue.
    bool StopCasting();
    // Stop casting and stop swinging, for reflect phases.
    bool StopEverything();
    // Attack the nearest creature of that entry instead of the current target.
    bool SwitchTargetTo(uint32 creatureEntry, float range = 60.0f);
    // Stop attacking the current target if it is of that entry, so the bot picks something else.
    bool AvoidTarget(uint32 creatureEntry);

    // Tell the master what the bot is reacting to. Rate limited by the caller's tick rate.
    void Announce(char const* what) const;
};

/**
 * One script per raid boss.
 *
 * Scripts are deliberately kept one-per-file and one-per-boss: an encounter can then be verified and
 * corrected on its own, and a mistake in one boss cannot affect any other.
 */
class PlayerbotBossAI
{
    public:
        virtual ~PlayerbotBossAI() {}

        // Creature entry this script reacts to
        virtual uint32 GetBossEntry() const = 0;
        // Used for logging and for the bot's chatter
        virtual char const* GetBossName() const = 0;

        // Called on every combat tick while a bot is fighting this boss.
        // Return true when the script handled the tick. The generic rotation is then skipped for
        // this tick, so a boss reaction can never be overridden by an ordinary attack.
        virtual bool OnCombatTick(PlayerbotBossContext& ctx) = 0;
};

class PlayerbotBossAIRegistry
{
    public:
        // Function-local static: safe against static initialisation order, which matters because the
        // boss scripts register themselves from file scope.
        static PlayerbotBossAIRegistry& instance();

        void Register(PlayerbotBossAI* script);
        PlayerbotBossAI* Find(uint32 creatureEntry) const;
        bool IsEmpty() const { return m_scripts.empty(); }

    private:
        std::map<uint32, PlayerbotBossAI*> m_scripts;
};

// Every boss file drops one of these at file scope to register itself
template<class T>
struct PlayerbotBossAIRegistrar
{
    PlayerbotBossAIRegistrar() { PlayerbotBossAIRegistry::instance().Register(new T()); }
};

#define REGISTER_PLAYERBOT_BOSS_AI(cls) static PlayerbotBossAIRegistrar<cls> s_playerbotBossRegistrar_##cls

#endif
