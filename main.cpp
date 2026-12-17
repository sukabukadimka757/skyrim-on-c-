#include "raylib.h"
#include "raymath.h"
#include "types.h"
#include "world.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

static void DrawRU(const Font& f, const char* txt, float x, float y, float sz, Color c) {
    DrawTextEx(f, txt, {x + 1.5f, y + 1.5f}, sz, 1.0f, {0, 0, 0, (unsigned char)(c.a * 0.75f)});
    DrawTextEx(f, txt, {x, y}, sz, 1.0f, c);
}

static void AddSkillXP(Player& p, int idx, float amount, std::string& toast, float& toastTimer) {
    if (idx < 0 || idx >= (int)p.skills.size()) return;
    Skill& s = p.skills[idx];
    s.xp += amount;
    if (s.xp >= s.nextXp) {
        s.xp -= s.nextXp;
        s.level++;
        s.nextXp *= 1.18f;
        p.level++;
        p.perkPoints++;
        p.maxHp += 10.0f;
        p.hp = p.maxHp;
        p.mana = p.maxMana;
        toast = "Повышен навык «" + s.name + "» до " + std::to_string(s.level) + "! (+1 очко перка)";
        toastTimer = 4.0f;
    }
}

static void AddItem(Player& p, const Item& it) {
    if (it.type != ItemType::Weapon) {
        for (auto& existing : p.inventory) {
            if (existing.id == it.id) {
                existing.count += it.count;
                return;
            }
        }
    }
    p.inventory.push_back(it);
}

static int CountLockpicks(const Player& p) {
    for (const auto& it : p.inventory)
        if (it.type == ItemType::Lockpick) return it.count;
    return 0;
}

static void ConsumeLockpick(Player& p) {
    for (auto it = p.inventory.begin(); it != p.inventory.end(); ++it) {
        if (it->type == ItemType::Lockpick) {
            it->count--;
            if (it->count <= 0) p.inventory.erase(it);
            return;
        }
    }
}

static std::string GetQuestObjectiveText(const Player& p) {
    switch (p.questStage) {
        case 0: return "Поговорите с Ярлом Торвальдом в деревне Морозный Предел";
        case 1: return p.hasAncientKey
            ? "Вы нашли Древний Ключ! Отправляйтесь в Курган Ветров на северо-востоке"
            : "Зачистите лагерь бандитов на востоке и вскройте сундук за Древним Ключом";
        case 2: return "Победите Драугра-Военачальника и изучите Стену Слов в Кургане Ветров";
        case 3: return "Поднимитесь на Пик Дракона (северо-запад) и одолейте Морозного Змея";
        case 4: return "Вернитесь к Ярлу Торвальду в Морозный Предел";
        default: return "Морозный Предел спасен! Исследуйте мир свободно.";
    }
}

static Vector3 GetQuestMarkerPos(const Player& p) {
    switch (p.questStage) {
        case 0: return { -46.0f, GetTerrainHeight(-46.0f, 36.0f), 36.0f };
        case 1: return p.hasAncientKey
            ? Vector3{ 4
