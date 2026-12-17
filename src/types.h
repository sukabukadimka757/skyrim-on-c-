#pragma once
#include "raylib.h"
#include <string>
#include <vector>

enum class GameUI {
    Playing,
    Inventory,
    Skills,
    Map,
    Journal,
    Dialogue,
    Lockpicking,
    GameOver,
    Victory
};

enum class ItemType {
    Weapon,
    Scroll,
    Food,
    Lockpick,
    Quest
};

struct Item {
    std::string id;
    std::string name;
    std::string desc;
    ItemType type;
    int value = 0;       // Урон / лечение / сила свитка
    int count = 1;
    Color tint = LIGHTGRAY;
    float range = 3.2f;
    float speed = 1.0f;
};

enum class SpellType {
    Fireball,
    FrostSpike,
    Healing
};

struct Skill {
    std::string name;
    int level = 15;
    float xp = 0.0f;
    float nextXp = 100.0f;
    int perkLevel = 0;
    std::string perkName;
    std::string perkDesc;
};

struct Landmark {
    std::string name;
    Vector3 pos;
    bool discovered = false;
    Color markerCol = GOLD;
};

struct Enemy {
    std::string name;
    int kind = 0; // 0 = Бандит, 1 = Драугр, 2 = Морозный Дракон
    Vector3 pos;
    Vector3 homePos;
    float yaw = 0.0f;
    float hp = 80.0f;
    float maxHp = 80.0f;
    float damage = 12.0f;
    float speed = 4.2f;
    float attackTimer = 0.0f;
    float walkPhase = 0.0f;
    float swingPhase = 0.0f;
    float aggroRange = 22.0f;
    bool alive = true;
    int questTag = 0; // 1 = лагерь бандитов, 2 = курган, 3 = босс дракон
};

struct NPC {
    std::string name;
    std::string role;
    Vector3 pos;
    float yaw = 0.0f;
    Color robeColor = DARKBLUE;
};

struct Chest {
    std::string name;
    Vector3 pos;
    float yaw = 0.0f;
    int difficulty = 1; // 1 = Новичок, 2 = Адепт, 3 = Мастер
    bool locked = true;
    bool opened = false;
    std::vector<Item> loot;
};

struct Projectile {
    Vector3 pos;
    Vector3 vel;
    Color color;
    float damage = 25.0f;
    float radius = 0.45f;
    float life = 3.0f;
    bool fromPlayer = true;
    bool isFrost = false;
};

struct Particle {
    Vector3 pos;
    Vector3 vel;
    Color color;
    float size = 0.15f;
    float life = 0.6f;
    float maxLife = 0.6f;
};

struct Player {
    Vector3 pos = { -42.0f, 5.0f, 38.0f };
    Vector3 vel = { 0.0f, 0.0f, 0.0f };
    float yaw = 0.7f;
    float pitch = 0.0f;
    bool onGround = false;

    float hp = 120.0f, maxHp = 120.0f;
    float mana = 100.0f, maxMana = 100.0f;
    float stamina = 100.0f, maxStamina = 100.0f;

    int level = 1;
    int perkPoints = 1;
    int gold = 50;

    int equippedWeaponIdx = 0;
    int equippedScrollIdx = -1;
    SpellType activeSpell = SpellType::Fireball;

    bool shoutUnlocked = false;
    float shoutCooldown = 0.0f;
    float attackCooldown = 0.0f;
    float swingAnim = 0.0f;
    float castAnim = 0.0f;
    float bobPhase = 0.0f;

    // Навыки: 0=Оружие, 1=Разрушение, 2=Восстановление, 3=Взлом, 4=Стойкость
    std::vector<Skill> skills;
    std::vector<Item> inventory;

    // Сюжетные стадии:
    // 0: Поговорить с Ярлом Торвальдом
    // 1: Зачистить лагерь бандитов и забрать Древний Ключ из запертого сундука
    // 2: Войти в Курган Ветров, победить Драугра-Военачальника и прочесть Стену Слов
    // 3: Одолеть Морозного Змея на Пике Дракона
    // 4: Вернуться к Ярлу Торвальду за титулом Довакина
    // 5: Сюжет завершен (свободная игра)
    int questStage = 0;
    bool hasAncientKey = false;
    bool wordWallRead = false;
    bool dragonSlain = false;
};

struct LockpickSession {
    Chest* target = nullptr;
    float sweetSpot = 0.0f;   // -75..75 градусов
    float sweetWidth = 18.0f;
    float pickAngle = 0.0f;
    float lockTurn = 0.0f;    // 0..90 градусов
    float pickHealth = 1.0f;
    float shake = 0.0f;
};
