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
            ? Vector3{ 42.0f, GetTerrainHeight(42.0f, -45.0f), -45.0f }
            : Vector3{ 35.0f, GetTerrainHeight(35.0f, 30.0f), 30.0f };
        case 2: return { 42.0f, GetTerrainHeight(42.0f, -49.0f), -49.0f };
        case 3: return { -55.0f, GetTerrainHeight(-55.0f, -55.0f), -55.0f };
        default: return { -46.0f, GetTerrainHeight(-46.0f, 36.0f), 36.0f };
    }
}

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(1280, 720, "SKYRIM: Морозный Предел (C++20 / Raylib)");
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);
    DisableCursor();

    Resources res = InitResources();

    // Инициализация игрока
    Player player{};
    player.pos = { -40.0f, GetTerrainHeight(-40.0f, 44.0f) + 1.8f, 44.0f };
    player.skills = {
        { "Оружие",         15, 0, 100, 0, "Воин-ветеран",     "+25% к урону ближнего боя за уровень" },
        { "Разрушение",     15, 0, 100, 0, "Мастер стихий",    "+30% урона и -20% маны на заклинания" },
        { "Восстановление", 15, 0, 100, 0, "Благодать",        "+35% к силе лечения и регенерации маны" },
        { "Взлом",          15, 0, 100, 0, "Ловкие пальцы",    "Расширяет зону взлома замка и прочность отмычек" },
        { "Стойкость",      15, 0, 100, 0, "Северная закалка", "+30 макс. HP и снижение входящего урона" }
    };
    player.inventory = {
        { "iron_sword",    "Железный меч",         "Надежный клинок стражника.",      ItemType::Weapon,   20, 1, LIGHTGRAY, 3.4f, 1.0f },
        { "nord_axe",      "Нордская секира",      "Тяжелая, но бьет сокрушительно.", ItemType::Weapon,   30, 1, {180,190,205,255}, 3.6f, 0.78f },
        { "scroll_fire",   "Свиток Огн. шторма",   "Мощный взрыв огня без затрат маны.", ItemType::Scroll, 65, 2, ORANGE },
        { "scroll_heal",   "Свиток Вел. лечения",  "Мгновенно восстанавливает 90 HP.",   ItemType::Scroll, 90, 2, GOLD },
        { "sweetroll",     "Сладкий рулет",        "Восстанавливает 35 HP и выносл.",    ItemType::Food,   35, 3, {230,195,140,255} },
        { "cheese",        "Сыр Эйдар",            "Классика Скайрима (+45 HP).",        ItemType::Food,   45, 2, YELLOW },
        { "lockpick",      "Отмычка",              "Нужна для вскрытия сундуков.",       ItemType::Lockpick, 1, 8, GRAY }
    };
    player.equippedWeaponIdx = 0;
    player.equippedScrollIdx = 2;

    // Точки интереса на карте
    std::vector<Landmark> landmarks = {
        { "Морозный Предел", { -45.0f, GetTerrainHeight(-45.0f, 40.0f), 40.0f }, true,  GOLD },
        { "Сторожевая башня",{ -12.0f, GetTerrainHeight(-12.0f, 38.0f), 38.0f }, true,  SKYBLUE },
        { "Лагерь бандитов", {  35.0f, GetTerrainHeight( 35.0f, 30.0f), 30.0f }, false, ORANGE },
        { "Курган Ветров",   {  42.0f, GetTerrainHeight( 42.0f,-45.0f),-45.0f }, false, PURPLE },
        { "Пик Дракона",     { -55.0f, GetTerrainHeight(-55.0f,-55.0f),-55.0f }, false, RED }
    };

    // NPC
    std::vector<NPC> npcs = {
        { "Ярл Торвальд", "Правитель Морозного Предела", { -46.0f, GetTerrainHeight(-46.0f, 36.0f), 36.0f }, 30.0f, {55, 72, 130, 255} },
        { "Кузнец Бьорн", "Мастер оружия",               { -39.0f, GetTerrainHeight(-39.0f, 33.0f), 33.0f }, -40.0f, {115, 62, 42, 255} }
    };

    // Враги
    std::vector<Enemy> enemies;
    auto addEnemy = [&](std::string name, int kind, float x, float z, float hp, float dmg, float spd, int tag) {
        Enemy e{};
        e.name = name; e.kind = kind;
        e.pos = { x, GetTerrainHeight(x, z), z };
        e.homePos = e.pos;
        e.hp = e.maxHp = hp; e.damage = dmg; e.speed = spd; e.questTag = tag;
        if (kind == 2) e.aggroRange = 36.0f;
        enemies.push_back(e);
    };
    addEnemy("Бандит-разбойник",   0, 31.0f, 32.0f,  75, 11, 4.5f, 1);
    addEnemy("Бандит-головорез",   0, 38.0f, 27.0f,  95, 14, 4.6f, 1);
    addEnemy("Главарь бандитов",   0, 36.0f, 34.0f, 125, 17, 4.8f, 1);
    addEnemy("Драугр-страж",       1, 38.0f,-40.0f, 115, 16, 4.2f, 2);
    addEnemy("Драугр-воин",        1, 46.0f,-42.0f, 135, 19, 4.3f, 2);
    addEnemy("Драугр-Военачальник",1, 42.0f,-46.0f, 210, 25, 4.5f, 2);
    addEnemy("Морозный Змей",      2,-55.0f,-55.0f, 480, 32, 6.2f, 3);

    // Сундуки (с замками и лутом)
    std::vector<Chest> chests = {
        {
            "Сундук стражи", { -14.0f, GetTerrainHeight(-14.0f, 35.0f), 35.0f }, 20.0f, 1, true, false,
            {
                { "lockpick", "Отмычка", "Нужна для взлома.", ItemType::Lockpick, 1, 5, GRAY },
                { "venison", "Рагу из оленины", "+60 HP и запас сил.", ItemType::Food, 60, 2, {190,110,60,255} },
                { "scroll_bolt", "Свиток Грозового разряда", "Удар молнии по врагам.", ItemType::Scroll, 80, 1, SKYBLUE }
            }
        },
        {
            "Сундук Главаря бандитов", { 36.0f, GetTerrainHeight(36.0f, 31.0f), 31.0f }, -35.0f, 2, true, false,
            {
                { "ancient_key", "Древний Ключ Кургана", "Открывает тайну Кургана Ветров.", ItemType::Quest, 1, 1, GOLD },
                { "steel_great", "Стальной двуручник", "Отлично сбалансированный меч.", ItemType::Weapon, 42, 1, {210,220,235,255}, 4.0f, 0.9f },
                { "lockpick", "Отмычка", "Нужна для взлома.", ItemType::Lockpick, 1, 4, GRAY }
            }
        },
        {
            "Сокровищница Кургана", { 46.0f, GetTerrainHeight(46.0f, -48.0f), -48.0f }, 10.0f, 3, true, false,
            {
                { "daedric_blade", "Даэдрический клинок", "Легендарное оружие древних.", ItemType::Weapon, 64, 1, {195,45,55,255}, 4.2f, 1.1f },
                { "scroll_fire", "Свиток Огн. шторма", "Мощный взрыв огня.", ItemType::Scroll, 65, 3, ORANGE },
                { "scroll_heal", "Свиток Вел. лечения", "+90 HP.", ItemType::Scroll, 90, 2, GOLD }
            }
        }
    };

    // Деревья и костры
    std::vector<Vector4> trees;
    for (int i = 0; i < 165; ++i) {
        float x = (Hash2D(i * 13, 7) - 0.5f) * (WORLD_SIZE * 0.85f);
        float z = (Hash2D(i * 29, 19) - 0.5f) * (WORLD_SIZE * 0.85f);
        float y = GetTerrainHeight(x, z);
        if (y < 3.0f || y > 13.0f) continue;
        if (std::hypot(x + 45, z - 40) < 16.0f) continue;
        if (std::hypot(x - 35, z - 30) < 11.0f) continue;
        if (std::hypot(x - 42, z + 45) < 12.0f) continue;
        if (std::hypot(x + 55, z + 55) < 18.0f) continue;
        trees.push_back({ x, y - 0.2f, z, 0.85f + Hash2D(i, 91) * 0.75f });
    }

    std::vector<Vector3> campfires = {
        { -43.0f, GetTerrainHeight(-43.0f, 38.0f) + 0.5f, 38.0f },
        {  34.0f, GetTerrainHeight( 34.0f, 29.0f) + 0.5f, 29.0f },
        {  42.0f, GetTerrainHeight( 42.0f,-45.0f) + 0.5f,-45.0f }
    };

    std::vector<Projectile> projectiles;
    std::vector<Particle> particles;

    GameUI ui = GameUI::Playing;
    LockpickSession lockpick{};
    NPC* activeNPC = nullptr;
    std::string toast = "Добро пожаловать в Морозный Предел! Подойдите к Ярлу (E).";
    float toastTimer = 5.5f;
    float timeOfDay = 0.28f; // Утро

    Camera3D cam{};
    cam.up = { 0, 1, 0 };
    cam.fovy = 68.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    auto spawnParticles = [&](Vector3 origin, Color col, int count, float spd) {
        for (int i = 0; i < count; ++i) {
            Particle pt{};
            pt.pos = origin;
            pt.vel = {
                ((float)GetRandomValue(-100, 100) / 100.0f) * spd,
                ((float)GetRandomValue(20, 120) / 100.0f) * spd,
                ((float)GetRandomValue(-100, 100) / 100.0f) * spd
            };
            pt.color = col;
            pt.size = 0.12f + (float)GetRandomValue(0, 15) / 100.0f;
            pt.life = pt.maxLife = 0.35f + (float)GetRandomValue(0, 45) / 100.0f;
            particles.push_back(pt);
        }
    };

    while (!WindowShouldClose()) {
        float dt = std::min(GetFrameTime(), 0.05f);
        if (toastTimer > 0.0f) toastTimer -= dt;

        // Переключение меню
        auto setUI = [&](GameUI next) {
            ui = next;
            if (ui == GameUI::Playing) DisableCursor();
            else EnableCursor();
        };

        if (IsKeyPressed(KEY_ESCAPE)) {
            if (ui != GameUI::Playing && ui != GameUI::GameOver) setUI(GameUI::Playing);
        }
        if (ui == GameUI::Playing || ui == GameUI::Inventory) {
            if (IsKeyPressed(KEY_I) || IsKeyPressed(KEY_TAB))
                setUI(ui == GameUI::Inventory ? GameUI::Playing : GameUI::Inventory);
        }
        if (ui == GameUI::Playing || ui == GameUI::Skills) {
            if (IsKeyPressed(KEY_K)) setUI(ui == GameUI::Skills ? GameUI::Playing : GameUI::Skills);
        }
        if (ui == GameUI::Playing || ui == GameUI::Map) {
            if (IsKeyPressed(KEY_M)) setUI(ui == GameUI::Map ? GameUI::Playing : GameUI::Map);
        }
        if (ui == GameUI::Playing || ui == GameUI::Journal) {
            if (IsKeyPressed(KEY_J)) setUI(ui == GameUI::Journal ? GameUI::Playing : GameUI::Journal);
        }

        // --- ИГРОВАЯ ЛОГИКА ---
        if (ui == GameUI::Playing) {
            timeOfDay += dt * 0.0045f;
            if (timeOfDay > 1.0f) timeOfDay -= 1.0f;

            // Обзор мышью
            Vector2 md = GetMouseDelta();
            player.yaw -= md.x * 0.0026f;
            player.pitch = std::clamp(player.pitch - md.y * 0.0026f, -1.25f, 1.25f);

            // Движение
            Vector3 fwd = { std::sin(player.yaw), 0.0f, std::cos(player.yaw) };
            Vector3 right = { -std::cos(player.yaw), 0.0f, std::sin(player.yaw) };
            Vector3 move = { 0, 0, 0 };
            if (IsKeyDown(KEY_W)) move = Vector3Add(move, fwd);
            if (IsKeyDown(KEY_S)) move = Vector3Subtract(move, fwd);
            if (IsKeyDown(KEY_D)) move = Vector3Add(move, right);
            if (IsKeyDown(KEY_A)) move = Vector3Subtract(move, right);

            bool sprinting = IsKeyDown(KEY_LEFT_SHIFT) && Vector3LengthSqr(move) > 0.01f && player.stamina > 5.0f;
            float moveSpd = sprinting ? 11.2f : (IsKeyDown(KEY_LEFT_CONTROL) ? 3.8f : 7.0f);
            if (sprinting) player.stamina = std::max(0.0f, player.stamina - 22.0f * dt);
            else player.stamina = std::min(player.maxStamina, player.stamina + 16.0f * dt);

            float manaRegen = 7.5f * (1.0f + player.skills[2].perkLevel * 0.35f);
            player.mana = std::min(player.maxMana, player.mana + manaRegen * dt);

            if (Vector3LengthSqr(move) > 0.001f) {
                move = Vector3Scale(Vector3Normalize(move), moveSpd * dt);
                player.pos.x = std::clamp(player.pos.x + move.x, -WORLD_SIZE * 0.44f, WORLD_SIZE * 0.44f);
                player.pos.z = std::clamp(player.pos.z + move.z, -WORLD_SIZE * 0.44f, WORLD_SIZE * 0.44f);
                player.bobPhase += dt * (sprinting ? 12.0f : 8.0f);
            }

            // Гравитация и высота ландшафта
            float groundY = GetTerrainHeight(player.pos.x, player.pos.z);
            if (player.onGround && IsKeyPressed(KEY_SPACE)) {
                player.vel.y = 7.8f;
                player.onGround = false;
            }
            player.vel.y -= 20.0f * dt;
            player.pos.y += player.vel.y * dt;
            if (player.pos.y <= groundY + 1.85f) {
                player.pos.y = groundY + 1.85f;
                player.vel.y = 0.0f;
                player.onGround = true;
            }

            // Открытие новых локаций
            for (auto& lm : landmarks) {
                if (!lm.discovered && Vector3Distance(player.pos, lm.pos) < 22.0f) {
                    lm.discovered = true;
                    toast = "Открыта локация: " + lm.name + " (доступно быстрое перемещение на карте M)";
                    toastTimer = 4.0f;
                }
            }

            // Быстрый выбор заклинаний (1-3)
            if (IsKeyPressed(KEY_ONE))   { player.activeSpell = SpellType::Fireball;   toast = "Заклинание: Огненный шар"; toastTimer = 2.0f; }
            if (IsKeyPressed(KEY_TWO))   { player.activeSpell = SpellType::FrostSpike; toast = "Заклинание: Ледяной шип";  toastTimer = 2.0f; }
            if (IsKeyPressed(KEY_THREE)) { player.activeSpell = SpellType::Healing;    toast = "Заклинание: Лечение";      toastTimer = 2.0f; }

            if (player.attackCooldown > 0.0f) player.attackCooldown -= dt;
            if (player.shoutCooldown > 0.0f)  player.shoutCooldown -= dt;
            if (player.swingAnim > 0.0f)      player.swingAnim = std::max(0.0f, player.swingAnim - dt * 3.5f);
            if (player.castAnim > 0.0f)       player.castAnim = std::max(0.0f, player.castAnim - dt * 2.8f);

            Vector3 lookDir = Vector3Normalize({
                std::sin(player.yaw) * std::cos(player.pitch),
                std::sin(player.pitch),
                std::cos(player.yaw) * std::cos(player.pitch)
            });

            // Ближний бой (ЛКМ)
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && player.attackCooldown <= 0.0f) {
                float baseDmg = 18.0f, reach = 3.5f, spd = 1.0f;
                if (player.equippedWeaponIdx >= 0 && player.equippedWeaponIdx < (int)player.inventory.size()) {
                    const Item& w = player.inventory[player.equippedWeaponIdx];
                    baseDmg = (float)w.value; reach = w.range; spd = w.speed;
                }
                float dmg = baseDmg * (1.0f + player.skills[0].level * 0.015f + player.skills[0].perkLevel * 0.25f);
                player.attackCooldown = 0.52f / spd;
                player.swingAnim = 1.0f;
                player.stamina = std::max(0.0f, player.stamina - 8.0f);

                for (auto& e : enemies) {
                    if (!e.alive) continue;
                    Vector3 toE = Vector3Subtract({e.pos.x, e.pos.y + 1.4f, e.pos.z}, player.pos);
                    float d = Vector3Length(toE);
                    float hitRadius = (e.kind == 2) ? reach + 3.2f : reach;
                    if (d < hitRadius && Vector3DotProduct(Vector3Normalize(toE), lookDir) > 0.45f) {
                        e.hp -= dmg;
                        spawnParticles({e.pos.x, e.pos.y + 1.5f, e.pos.z}, RED, 10, 4.0f);
                        AddSkillXP(player, 0, 22.0f, toast, toastTimer);
                        if (e.hp <= 0.0f) {
                            e.alive = false;
                            player.gold += (e.kind == 2 ? 500 : 35);
                            toast = "Повержен: " + e.name + "!";
                            toastTimer = 3.0f;
                            if (e.kind == 2) {
                                player.dragonSlain = true;
                                if (player.questStage == 3) player.questStage = 4;
                                toast = "Морозный Змей повержен! Вернитесь к Ярлу Торвальду!";
                                toastTimer = 5.0f;
                            }
                        }
                    }
                }
            }

            // Магия (ПКМ)
            if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && player.castAnim <= 0.1f) {
                float costMult = std::max(0.4f, 1.0f - player.skills[1].perkLevel * 0.20f);
                float dmgMult  = 1.0f + player.skills[1].level * 0.015f + player.skills[1].perkLevel * 0.30f;

                if (player.activeSpell == SpellType::Healing) {
                    float cost = 22.0f * costMult;
                    if (player.mana >= cost) {
                        player.mana -= cost;
                        float heal = 35.0f * (1.0f + player.skills[2].perkLevel * 0.35f);
                        player.hp = std::min(player.maxHp, player.hp + heal);
                        player.castAnim = 1.0f;
                        AddSkillXP(player, 2, 24.0f, toast, toastTimer);
                        spawnParticles(Vector3Add(player.pos, Vector3Scale(lookDir, 1.5f)), GOLD, 12, 2.5f);
                    }
                } else {
                    float cost = 20.0f * costMult;
                    if (player.mana >= cost) {
                        player.mana -= cost;
                        player.castAnim = 1.0f;
                        Projectile pr{};
                        pr.pos = Vector3Add(player.pos, Vector3Scale(lookDir, 1.2f));
                        pr.vel = Vector3Scale(lookDir, 32.0f);
                        pr.isFrost = (player.activeSpell == SpellType::FrostSpike);
                        pr.color = pr.isFrost ? SKYBLUE : ORANGE;
                        pr.damage = (pr.isFrost ? 28.0f : 34.0f) * dmgMult;
                        projectiles.push_back(pr);
                        AddSkillXP(player, 1, 18.0f, toast, toastTimer);
                    }
                }
            }

            // Использование свитка магии (Q)
            if (IsKeyPressed(KEY_Q)) {
                int sIdx = -1;
                if (player.equippedScrollIdx >= 0 && player.equippedScrollIdx < (int)player.inventory.size() &&
                    player.inventory[player.equippedScrollIdx].type == ItemType::Scroll) {
                    sIdx = player.equippedScrollIdx;
                } else {
                    for (int i = 0; i < (int)player.inventory.size(); ++i)
                        if (player.inventory[i].type == ItemType::Scroll) { sIdx = i; break; }
                }
                if (sIdx != -1) {
                    Item sc = player.inventory[sIdx];
                    player.inventory[sIdx].count--;
                    if (player.inventory[sIdx].count <= 0) {
                        player.inventory.erase(player.inventory.begin() + sIdx);
                        player.equippedScrollIdx = -1;
                    }
                    player.castAnim = 1.0f;
                    if (sc.id == "scroll_heal") {
                        player.hp = std::min(player.maxHp, player.hp + (float)sc.value);
                        spawnParticles(Vector3Add(player.pos, Vector3Scale(lookDir, 1.4f)), GOLD, 22, 4.0f);
                        toast = "Использован " + sc.name + " (+HP)";
                        toastTimer = 2.5f;
                    } else {
                        // Мощный AoE-разряд вокруг игрока и вперед
                        Vector3 blast = Vector3Add(player.pos, Vector3Scale(lookDir, 6.0f));
                        spawnParticles(blast, sc.tint, 35, 9.0f);
                        for (auto& e : enemies) {
                            if (e.alive && Vector3Distance(e.pos, blast) < 13.0f) {
                                e.hp -= (float)sc.value;
                                if (e.hp <= 0.0f) {
                                    e.alive = false;
                                    if (e.kind == 2) { player.dragonSlain = true; if (player.questStage == 3) player.questStage = 4; }
                                }
                            }
                        }
                        AddSkillXP(player, 1, 35.0f, toast, toastTimer);
                        toast = "Активирован " + sc.name + "!";
                        toastTimer = 2.5f;
                    }
                } else {
                    toast = "Нет свитков магии в инвентаре.";
                    toastTimer = 2.0f;
                }
            }

            // Драконий крик «Фус Ро Да» (Z)
            if (IsKeyPressed(KEY_Z)) {
                if (!player.shoutUnlocked) {
                    toast = "Вы еще не изучили Слово Силы в Кургане Ветров.";
                    toastTimer = 2.5f;
                } else if (player.shoutCooldown <= 0.0f) {
                    player.shoutCooldown = 9.0f;
                    toast = "ФУС... РО ДА!";
                    toastTimer = 2.5f;
                    spawnParticles(Vector3Add(player.pos, Vector3Scale(lookDir, 3.0f)), SKYBLUE, 30, 12.0f);
                    for (auto& e : enemies) {
                        if (!e.alive) continue;
                        Vector3 toE = Vector3Subtract(e.pos, player.pos);
                        if (Vector3Length(toE) < 18.0f && Vector3DotProduct(Vector3Normalize(toE), lookDir) > 0.4f) {
                            Vector3 push = Vector3Scale(Vector3Normalize(toE), e.kind == 2 ? 6.0f : 12.0f);
                            e.pos.x += push.x; e.pos.z += push.z;
                            e.pos.y = GetTerrainHeight(e.pos.x, e.pos.z);
                            e.hp -= 45.0f;
                            if (e.hp <= 0.0f) {
                                e.alive = false;
                                if (e.kind == 2) { player.dragonSlain = true; if (player.questStage == 3) player.questStage = 4; }
                            }
                        }
                    }
                }
            }

            // Взаимодействие (E): NPC, сундуки, Стена Слов
            if (IsKeyPressed(KEY_E)) {
                bool handled = false;
                for (auto& npc : npcs) {
                    if (Vector3Distance(player.pos, npc.pos) < 4.2f) {
                        activeNPC = &npc;
                        setUI(GameUI::Dialogue);
                        handled = true;
                        break;
                    }
                }
                if (!handled) {
                    for (auto& ch : chests) {
                        if (Vector3Distance(player.pos, ch.pos) < 3.6f && !ch.opened) {
                            if (ch.locked) {
                                if (CountLockpicks(player) <= 0) {
                                    toast = "Сундук заперт, а отмычек нет!";
                                    toastTimer = 3.0f;
                                } else {
                                    lockpick.target = &ch;
                                    lockpick.sweetSpot = (float)GetRandomValue(-68, 68);
                                    lockpick.sweetWidth = std::max(8.0f, 22.0f - ch.difficulty * 4.5f + player.skills[3].perkLevel * 5.0f);
                                    lockpick.pickAngle = 0.0f;
                                    lockpick.lockTurn = 0.0f;
                                    lockpick.pickHealth = 1.0f;
                                    setUI(GameUI::Lockpicking);
                                }
                            } else {
                                ch.opened = true;
                                for (const auto& it : ch.loot) AddItem(player, it);
                                toast = "Сундук обыскан!";
                                toastTimer = 3.0f;
                            }
                            handled = true;
                            break;
                        }
                    }
                }
                if (!handled) {
                    Vector3 wallPos = { 42.0f, GetTerrainHeight(42.0f, -51.0f), -51.0f };
                    if (Vector3Distance(player.pos, wallPos) < 6.5f) {
                        if (!player.wordWallRead) {
                            player.wordWallRead = true;
                            player.shoutUnlocked = true;
                            if (player.questStage <= 2) player.questStage = 3;
                            spawnParticles({wallPos.x, wallPos.y + 3.0f, wallPos.z}, SKYBLUE, 40, 8.0f);
                            toast = "Изучено Слово Силы: ФУС РО ДА (клавиша Z)! Отправляйтесь на Пик Дракона!";
                            toastTimer = 6.0f;
                        } else {
                            toast = "Древние руны мягко светятся силой Голоса.";
                            toastTimer = 2.5f;
                        }
                    }
                }
            }

            // ИИ врагов
            for (auto& e : enemies) {
                if (!e.alive) continue;
                float dist = Vector3Distance(player.pos, e.pos);
                if (e.attackTimer > 0.0f) e.attackTimer -= dt;
                if (e.swingPhase > 0.0f) e.swingPhase = std::max(0.0f, e.swingPhase - dt * 2.5f);

                if (dist < e.aggroRange) {
                    Vector3 toP = Vector3Subtract(player.pos, e.pos);
                    e.yaw = std::atan2(toP.x, toP.z) * RAD2DEG;
                    float stopDist = (e.kind == 2) ? 6.5f : 2.5f;
                    if (dist > stopDist) {
                        Vector3 dir = Vector3Normalize({toP.x, 0, toP.z});
                        e.pos.x += dir.x * e.speed * dt;
                        e.pos.z += dir.z * e.speed * dt;
                        e.pos.y = GetTerrainHeight(e.pos.x, e.pos.z);
                        e.walkPhase += dt * (e.kind == 2 ? 4.5f : 7.5f);
                    } else if (e.attackTimer <= 0.0f) {
                        e.attackTimer = (e.kind == 2) ? 1.8f : 1.35f;
                        e.swingPhase = 1.0f;
                        float dmgReduction = std::max(0.45f, 1.0f - player.skills[4].perkLevel * 0.14f);
                        player.hp -= e.damage * dmgReduction;
                        AddSkillXP(player, 4, 15.0f, toast, toastTimer);
                        if (player.hp <= 0.0f) {
                            player.hp = 0.0f;
                            setUI(GameUI::GameOver);
                        }
                    }
                    // Дракон периодически выпускает морозное дыхание на дистанции
                    if (e.kind == 2 && dist > 9.0f && dist < 30.0f && e.attackTimer <= 0.0f) {
                        e.attackTimer = 2.6f;
                        Projectile pr{};
                        pr.pos = { e.pos.x, e.pos.y + 4.0f, e.pos.z };
                        pr.vel = Vector3Scale(Vector3Normalize(Vector3Subtract(player.pos, pr.pos)), 24.0f);
                        pr.color = SKYBLUE;
                        pr.damage = 22.0f;
                        pr.radius = 0.75f;
                        pr.fromPlayer = false;
                        pr.isFrost = true;
                        projectiles.push_back(pr);
                    }
                } else if (e.kind == 2) {
                    e.walkPhase += dt * 3.0f; // Дракон машет крыльями даже на месте
                }
            }

            // Снаряды
            for (int i = (int)projectiles.size() - 1; i >= 0; --i) {
                auto& pr = projectiles[i];
                pr.pos = Vector3Add(pr.pos, Vector3Scale(pr.vel, dt));
                pr.life -= dt;
                bool hit = (pr.life <= 0.0f || pr.pos.y <= GetTerrainHeight(pr.pos.x, pr.pos.z));
                if (!hit && pr.fromPlayer) {
                    for (auto& e : enemies) {
                        if (!e.alive) continue;
                        float rad = (e.kind == 2) ? 3.8f : 1.3f;
                        if (Vector3Distance(pr.pos, {e.pos.x, e.pos.y + 1.6f, e.pos.z}) < rad) {
                            e.hp -= pr.damage;
                            hit = true;
                            if (e.hp <= 0.0f) {
                                e.alive = false;
                                player.gold += (e.kind == 2 ? 500 : 35);
                                toast = "Повержен: " + e.name + "!";
                                toastTimer = 3.0f;
                                if (e.kind == 2) { player.dragonSlain = true; if (player.questStage == 3) player.questStage = 4; }
                            }
                            break;
                        }
                    }
                } else if (!hit && !pr.fromPlayer) {
                    if (Vector3Distance(pr.pos, player.pos) < 1.5f) {
                        player.hp -= pr.damage;
                        hit = true;
                        if (player.hp <= 0.0f) { player.hp = 0.0f; setUI(GameUI::GameOver); }
                    }
                }
                if (hit) {
                    spawnParticles(pr.pos, pr.color, 14, 5.5f);
                    projectiles.erase(projectiles.begin() + i);
                }
            }

            // Частицы + дым/искры костров
            for (const auto& cf : campfires) {
                if (GetRandomValue(0, 100) < 25)
                    spawnParticles(cf, GetRandomValue(0, 1) ? ORANGE : YELLOW, 1, 1.5f);
            }
            for (int i = (int)particles.size() - 1; i >= 0; --i) {
                particles[i].pos = Vector3Add(particles[i].pos, Vector3Scale(particles[i].vel, dt));
                particles[i].life -= dt;
                if (particles[i].life <= 0.0f) particles.erase(particles.begin() + i);
            }
        }

        // --- МИНИ-ИГРА ВЗЛОМА ЗАМКА ---
        if (ui == GameUI::Lockpicking && lockpick.target) {
            if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  lockpick.pickAngle = std::max(-80.0f, lockpick.pickAngle - 90.0f * dt);
            if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) lockpick.pickAngle = std::min( 80.0f, lockpick.pickAngle + 90.0f * dt);

            float distFromSweet = std::abs(lockpick.pickAngle - lockpick.sweetSpot);
            float maxTurn = (distFromSweet <= lockpick.sweetWidth)
                ? 90.0f
                : std::max(8.0f, 90.0f - (distFromSweet - lockpick.sweetWidth) * 2.2f);

            if (IsKeyDown(KEY_W) || IsKeyDown(KEY_SPACE)) {
                if (lockpick.lockTurn < maxTurn) {
                    lockpick.lockTurn = std::min(maxTurn, lockpick.lockTurn + 115.0f * dt);
                    lockpick.shake = 0.0f;
                } else {
                    lockpick.shake = std::sin((float)GetTime() * 60.0f) * 5.0f;
                    float breakRate = 0.72f / (1.0f + player.skills[3].perkLevel * 0.25f);
                    lockpick.pickHealth -= breakRate * dt;
                    if (lockpick.pickHealth <= 0.0f) {
                        ConsumeLockpick(player);
                        lockpick.pickHealth = 1.0f;
                        lockpick.lockTurn = 0.0f;
                        if (CountLockpicks(player) <= 0) {
                            toast = "Все отмычки сломались!";
                            toastTimer = 3.0f;
                            setUI(GameUI::Playing);
                        }
                    }
                }
                if (lockpick.lockTurn >= 88.0f) {
                    Chest* ch = lockpick.target;
                    ch->locked = false;
                    ch->opened = true;
                    std::string lootStr = "Взломано! Получено: ";
                    for (const auto& it : ch->loot) {
                        AddItem(player, it);
                        lootStr += it.name + ", ";
                        if (it.id == "ancient_key") {
                            player.hasAncientKey = true;
                            if (player.questStage <= 1) player.questStage = 2;
                        }
                    }
                    AddSkillXP(player, 3, 45.0f * ch->difficulty, toast, toastTimer);
                    toast = lootStr;
                    toastTimer = 4.5f;
                    setUI(GameUI::Playing);
                }
            } else {
                lockpick.lockTurn = std::max(0.0f, lockpick.lockTurn - 140.0f * dt);
                lockpick.shake = 0.0f;
            }
        }

        // Обновление камеры от 1-го лица
        float bobY = std::sin(player.bobPhase) * 0.06f;
        cam.position = { player.pos.x, player.pos.y + bobY, player.pos.z };
        cam.target = Vector3Add(cam.position, {
            std::sin(player.yaw) * std::cos(player.pitch),
            std::sin(player.pitch),
            std::cos(player.yaw) * std::cos(player.pitch)
        });

        // Параметры неба, солнца и теней
        float sunAngle = timeOfDay * PI * 2.0f;
        Vector3 sunDir = Vector3Normalize({ std::cos(sunAngle), std::max(0.18f, std::sin(sunAngle)), 0.45f });
        float dayFactor = std::clamp(std::sin(sunAngle) * 1.4f + 0.35f, 0.12f, 1.0f);

        Vector3 lightColor   = { Lerp(0.35f, 1.05f, dayFactor), Lerp(0.45f, 0.98f, dayFactor), Lerp(0.70f, 0.88f, dayFactor) };
        Vector3 ambientColor = { Lerp(0.16f, 0.42f, dayFactor), Lerp(0.20f, 0.48f, dayFactor), Lerp(0.32f, 0.58f, dayFactor) };
        Vector3 fogColor     = { Lerp(0.08f, 0.62f, dayFactor), Lerp(0.11f, 0.72f, dayFactor), Lerp(0.18f, 0.84f, dayFactor) };
        Color skyCol = { (unsigned char)(fogColor.x * 255), (unsigned char)(fogColor.y * 255), (unsigned char)(fogColor.z * 255), 255 };

        // Матрица света следует за игроком для четких теней вокруг
        Vector3 shadowCenter = { std::floor(player.pos.x), 6.0f, std::floor(player.pos.z) };
        Vector3 lightPos = Vector3Add(shadowCenter, Vector3Scale(sunDir, 95.0f));
        Matrix lightView = MatrixLookAt(lightPos, shadowCenter, {0, 1, 0});
        Matrix lightProj = MatrixOrtho(-68.0, 68.0, -68.0, 68.0, 1.0, 220.0);
        Matrix lightVP = MatrixMultiply(lightView, lightProj);

        SetShaderValueMatrix(res.depthShader, res.locDepthLightVP, lightVP);
        SetShaderValueMatrix(res.lightShader, res.locLightVP, lightVP);
        float vpArr[3] = { cam.position.x, cam.position.y, cam.position.z };
        float ldArr[3] = { sunDir.x, sunDir.y, sunDir.z };
        float lcArr[3] = { lightColor.x, lightColor.y, lightColor.z };
        float acArr[3] = { ambientColor.x, ambientColor.y, ambientColor.z };
        float fcArr[3] = { fogColor.x, fogColor.y, fogColor.z };
        float fogDens = 0.0082f;
        SetShaderValue(res.lightShader, res.locViewPos, vpArr, SHADER_UNIFORM_VEC3);
        SetShaderValue(res.lightShader, res.locLightDir, ldArr, SHADER_UNIFORM_VEC3);
        SetShaderValue(res.lightShader, res.locLightColor, lcArr, SHADER_UNIFORM_VEC3);
        SetShaderValue(res.lightShader, res.locAmbientColor, acArr, SHADER_UNIFORM_VEC3);
        SetShaderValue(res.lightShader, res.locFogColor, fcArr, SHADER_UNIFORM_VEC3);
        SetShaderValue(res.lightShader, res.locFogDensity, &fogDens, SHADER_UNIFORM_FLOAT);

        // Точечные источники света (костры + летящие снаряды)
        Vector3 pPos[4]{};
        Vector3 pCol[4]{};
        int pCount = 0;
        float flick = 0.85f + std::sin((float)GetTime() * 14.0f) * 0.15f;
        for (const auto& cf : campfires) {
            if (pCount < 3) { pPos[pCount] = cf; pCol[pCount] = {1.0f * flick, 0.55f * flick, 0.15f}; pCount++; }
        }
        if (!projectiles.empty() && pCount < 4) {
            pPos[pCount] = projectiles[0].pos;
            pCol[pCount] = projectiles[0].isFrost ? Vector3{0.35f, 0.8f, 1.0f} : Vector3{1.0f, 0.5f, 0.1f};
            pCount++;
        }
        SetShaderValue(res.lightShader, res.locPointCount, &pCount, SHADER_UNIFORM_INT);
        SetShaderValueV(res.lightShader, res.locPointPos, pPos, SHADER_UNIFORM_VEC3, 4);
        SetShaderValueV(res.lightShader, res.locPointColor, pCol, SHADER_UNIFORM_VEC3, 4);

        // Общая функция рендера мира (используется и для теней, и для основного кадра)
        auto renderScene = [&](bool shadowPass) {
            DrawModelPass(res.modTerrain, res, {0,0,0}, {0,1,0}, 0, {1,1,1}, WHITE, shadowPass);

            // Дома Морозного Предела
            DrawNordicHouse(res, {-52.0f, GetTerrainHeight(-52.0f, 40.0f), 40.0f},  15.0f, shadowPass);
            DrawNordicHouse(res, {-44.0f, GetTerrainHeight(-44.0f, 29.0f), 29.0f}, -10.0f, shadowPass);
            DrawNordicHouse(res, {-35.0f, GetTerrainHeight(-35.0f, 43.0f), 43.0f},  75.0f, shadowPass);

            // Башня и руины Кургана
            DrawWatchtower(res, {-12.0f, GetTerrainHeight(-12.0f, 38.0f), 38.0f}, shadowPass);
            DrawWordWall(res, {42.0f, GetTerrainHeight(42.0f, -51.0f), -51.0f}, 0.0f, shadowPass);

            // Деревья
            for (const auto& t : trees) {
                if (Vector2Distance({player.pos.x, player.pos.z}, {t.x, t.z}) < (shadowPass ? 75.0f : 135.0f))
                    DrawPineTree(res, {t.x, t.y, t.z}, t.w, shadowPass);
            }

            // Сундуки
            for (const auto& ch : chests)
                DrawChestModel(res, ch.pos, ch.yaw, ch.opened, shadowPass);

            // NPC
            for (const auto& npc : npcs)
                DrawHumanoid(res, npc.pos, npc.yaw, 0.0f, 0.0f, npc.robeColor, {225,190,165,255}, false, shadowPass);

            // Враги
            for (const auto& e : enemies) {
                if (!e.alive) continue;
                if (e.kind == 2) {
                    DrawDragon(res, e.pos, e.yaw, e.walkPhase, shadowPass);
                } else {
                    Color arm = (e.kind == 1) ? Color{85, 105, 115, 255} : Color{115, 65, 48, 255};
                    Color skn = (e.kind == 1) ? Color{130, 155, 165, 255} : Color{215, 175, 150, 255};
                    DrawHumanoid(res, e.pos, e.yaw, e.walkPhase, e.swingPhase, arm, skn, true, shadowPass);
                }
            }
        };

        // 1) ПРОХОД КАРТЫ ТЕНЕЙ (2048x2048)
        BeginTextureMode(res.shadowMap);
            ClearBackground(WHITE);
            BeginMode3D(cam);
                renderScene(true);
            EndMode3D();
        EndTextureMode();

        // 2) ОСНОВНОЙ 3D-РЕНДЕР
        BeginDrawing();
        ClearBackground(skyCol);

        BeginMode3D(cam);
            renderScene(false);

            // Костры, снаряды и частицы (светящиеся)
            for (const auto& cf : campfires) {
                DrawSphere(cf, 0.35f, ORANGE);
                DrawCylinder({cf.x, cf.y - 0.35f, cf.z}, 0.65f, 0.75f, 0.28f, 8, DARKBROWN);
            }
            for (const auto& pr : projectiles)
                DrawSphere(pr.pos, pr.radius, pr.color);
            for (const auto& pt : particles)
                DrawCube(pt.pos, pt.size, pt.size, pt.size, Fade(pt.color, pt.life / pt.maxLife));
        EndMode3D();

        int W = GetScreenWidth();
        int H = GetScreenHeight();

        // 3) ОРУЖИЕ И МАГИЯ ОТ 1-ГО ЛИЦА (HUD-проекция)
        if (ui == GameUI::Playing) {
            float swingX = std::sin(player.swingAnim * PI) * 130.0f;
            float swingY = std::sin(player.swingAnim * PI) * 70.0f;
            float bobX = std::cos(player.bobPhase * 0.5f) * 8.0f;
            Color wCol = LIGHTGRAY;
            if (player.equippedWeaponIdx >= 0 && player.equippedWeaponIdx < (int)player.inventory.size())
                wCol = player.inventory[player.equippedWeaponIdx].tint;

            // Правая рука: клинок
            Vector2 grip = { W * 0.78f - swingX + bobX, H * 0.96f - swingY };
            Vector2 tip  = { W * 0.66f - swingX * 1.6f + bobX, H * 0.52f - swingY * 0.5f };
            DrawLineEx(grip, tip, 18.0f, {30, 32, 38, 220});
            DrawLineEx(grip, tip, 12.0f, wCol);
            DrawCircleV(grip, 14.0f, DARKBROWN);

            // Левая рука: аура заклинания
            Color spCol = (player.activeSpell == SpellType::Fireball) ? ORANGE :
                          (player.activeSpell == SpellType::FrostSpike ? SKYBLUE : GOLD);
            float pulse = 22.0f + std::sin((float)GetTime() * 6.0f) * 4.0f + player.castAnim * 24.0f;
            DrawCircle( (int)(W * 0.16f - bobX), (int)(H * 0.84f), pulse + 10.0f, Fade(spCol, 0.25f) );
            DrawCircle( (int)(W * 0.16f - bobX), (int)(H * 0.84f), pulse * 0.6f, Fade(spCol, 0.85f) );

            // Прицел
            DrawCircle(W / 2, H / 2, 2.5f, WHITE);
            DrawCircleLines(W / 2, H / 2, 7.0f, Fade(WHITE, 0.45f));

            // Компас Skyrim сверху
            int cw = 380, cx = W / 2 - cw / 2, cy = 18;
            DrawRectangle(cx, cy, cw, 28, {15, 18, 24, 180});
            DrawRectangleLines(cx, cy, cw, 28, {175, 155, 110, 200});
            auto drawCompassMark = [&](float worldAngle, const char* label, Color col) {
                float diff = worldAngle - player.yaw;
                while (diff > PI) diff -= 2 * PI;
                while (diff < -PI) diff += 2 * PI;
                if (std::abs(diff) < 1.25f) {
                    float px = W / 2.0f - (diff / 1.25f) * (cw * 0.46f);
                    DrawRU(res.font, label, px - 6, (float)cy + 4, 20, col);
                }
            };
            drawCompassMark(0.0f, "Ю", WHITE);
            drawCompassMark(PI, "С", WHITE);
            drawCompassMark(PI * 0.5f, "В", WHITE);
            drawCompassMark(-PI * 0.5f, "З", WHITE);
            Vector3 qPos = GetQuestMarkerPos(player);
            float qAng = std::atan2(qPos.x - player.pos.x, qPos.z - player.pos.z);
            drawCompassMark(qAng, "◆", GOLD);

            // Полосы HP / Маны / Выносливости
            auto drawBar = [&](int x, int y, int w, float val, float mx, Color c, const char* lbl) {
                DrawRectangle(x, y, w, 16, {18, 20, 24, 200});
                DrawRectangle(x + 2, y + 2, (int)((w - 4) * std::clamp(val / mx, 0.0f, 1.0f)), 12, c);
                DrawRectangleLines(x, y, w, 16, {160, 150, 130, 180});
                DrawRU(res.font, lbl, (float)x, (float)y - 20, 17, LIGHTGRAY);
            };
            drawBar(24, H - 36, 200, player.mana, player.maxMana, {45, 125, 235, 255}, "Магия");
            drawBar(W / 2 - 110, H - 36, 220, player.hp, player.maxHp, {195, 42, 42, 255}, "Здоровье");
            drawBar(W - 224, H - 36, 200, player.stamina, player.maxStamina, {52, 175, 78, 255}, "Запас сил");

            // Полоска HP ближайшего врага
            for (const auto& e : enemies) {
                if (e.alive && Vector3Distance(player.pos, e.pos) < 20.0f) {
                    DrawRU(res.font, e.name.c_str(), W / 2.0f - 95, 56, 22, {255, 210, 190, 255});
                    DrawRectangle(W / 2 - 120, 82, 240, 12, {20, 10, 10, 200});
                    DrawRectangle(W / 2 - 118, 84, (int)(236 * (e.hp / e.maxHp)), 8, RED);
                    break;
                }
            }

            // Подсказка взаимодействия (E)
            for (const auto& npc : npcs)
                if (Vector3Distance(player.pos, npc.pos) < 4.2f)
                    DrawRU(res.font, TextFormat("[E] Говорить: %s", npc.name.c_str()), W / 2.0f - 110, H / 2.0f + 26, 22, GOLD);
            for (const auto& ch : chests)
                if (!ch.opened && Vector3Distance(player.pos, ch.pos) < 3.6f)
                    DrawRU(res.font, TextFormat("[E] %s: %s", ch.locked ? "Взломать" : "Открыть", ch.name.c_str()),
                           W / 2.0f - 130, H / 2.0f + 26, 22, GOLD);
            if (Vector3Distance(player.pos, {42.0f, GetTerrainHeight(42.0f, -51.0f), -51.0f}) < 6.5f)
                DrawRU(res.font, "[E] Изучить Стену Слов", W / 2.0f - 105, H / 2.0f + 26, 22, SKYBLUE);

            // Подсказки клавиш и текущее задание
            DrawRU(res.font, TextFormat("Задание: %s", GetQuestObjectiveText(player).c_str()), 18, 56, 19, {235, 225, 185, 255});
            DrawRU(res.font, "[I] Инвентарь  [K] Навыки  [M] Карта  [J] Журнал  [1-3] Магия  [Q] Свиток  [Z] Крик",
                   18, (float)H - 76, 16, {210, 215, 225, 210});
        }

        // --- ЭКРАН ИНВЕНТАРЯ (I / Tab) ---
        if (ui == GameUI::Inventory) {
            DrawRectangle(0, 0, W, H, {8, 10, 16, 210});
            DrawRU(res.font, TextFormat("ИНВЕНТАРЬ  |  Золото: %d  |  Отмычки: %d", player.gold, CountLockpicks(player)), 60, 42, 30, GOLD);
            DrawRU(res.font, "Кликните по предмету, чтобы экипировать или использовать. [ESC / I] — закрыть", 60, 80, 18, LIGHTGRAY);

            int y = 124;
            for (int i = 0; i < (int)player.inventory.size(); ++i) {
                const Item& it = player.inventory[i];
                Rectangle r = { 60.0f, (float)y, (float)W - 120.0f, 44.0f };
                bool hov = CheckCollisionPointRec(GetMousePosition(), r);
                bool eq = (i == player.equippedWeaponIdx || i == player.equippedScrollIdx);
                DrawRectangleRec(r, hov ? Color{55, 62, 78, 220} : Color{26, 30, 40, 200});
                DrawRectangleLinesEx(r, 1.0f, eq ? GOLD : Color{90, 95, 110, 180});

                const char* tag = (it.type == ItemType::Weapon) ? "[Оружие]" :
                                  (it.type == ItemType::Scroll) ? "[Свиток]" :
                                  (it.type == ItemType::Food)   ? "[Еда]" :
                                  (it.type == ItemType::Lockpick) ? "[Отмычки]" : "[Квест]";
                DrawRU(res.font, TextFormat("%s %s (x%d) %s", tag, it.name.c_str(), it.count, eq ? "[АКТИВНО]" : ""),
                       r.x + 14, r.y + 10, 21, eq ? GOLD : WHITE);
                DrawRU(res.font, it.desc.c_str(), r.x + 480, r.y + 12, 18, LIGHTGRAY);

                if (hov && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    if (it.type == ItemType::Weapon) {
                        player.equippedWeaponIdx = i;
                        toast = "Экипировано: " + it.name; toastTimer = 2.0f;
                    } else if (it.type == ItemType::Scroll) {
                        player.equippedScrollIdx = i;
                        toast = "Выбран свиток (жми Q в бою): " + it.name; toastTimer = 2.5f;
                    } else if (it.type == ItemType::Food) {
                        player.hp = std::min(player.maxHp, player.hp + (float)it.value);
                        player.stamina = std::min(player.maxStamina, player.stamina + 35.0f);
                        toast = "Съедено: " + it.name; toastTimer = 2.0f;
                        player.inventory[i].count--;
                        if (player.inventory[i].count <= 0) {
                            player.inventory.erase(player.inventory.begin() + i);
                            if (player.equippedWeaponIdx > i) player.equippedWeaponIdx--;
                            if (player.equippedScrollIdx > i) player.equippedScrollIdx--;
                        }
                        break;
                    }
                }
                y += 52;
            }
        }

        // --- ЭКРАН НАВЫКОВ И ПЕРКОВ (K) ---
        if (ui == GameUI::Skills) {
            DrawRectangle(0, 0, W, H, {6, 10, 24, 225});
            DrawRU(res.font, TextFormat("СОЗВЕЗДИЯ НАВЫКОВ  |  Уровень: %d  |  Очков перков: %d", player.level, player.perkPoints),
                   60, 42, 30, SKYBLUE);
            DrawRU(res.font, "Нажмите на навык, чтобы вложить очко перка. [ESC / K] — закрыть", 60, 80, 18, LIGHTGRAY);

            int y = 130;
            for (int i = 0; i < (int)player.skills.size(); ++i) {
                Skill& s = player.skills[i];
                Rectangle r = { 60.0f, (float)y, (float)W - 120.0f, 82.0f };
                bool hov = CheckCollisionPointRec(GetMousePosition(), r);
                DrawRectangleRec(r, hov ? Color{35, 48, 78, 225} : Color{18, 26, 46, 210});
                DrawRectangleLinesEx(r, 1.5f, SKYBLUE);

                DrawRU(res.font, TextFormat("%s — ур. %d  |  Перк: %s [%d/3]",
                       s.name.c_str(), s.level, s.perkName.c_str(), s.perkLevel), r.x + 18, r.y + 12, 23, GOLD);
                DrawRU(res.font, s.perkDesc.c_str(), r.x + 18, r.y + 44, 18, WHITE);
                DrawRectangle((int)r.x + 680, (int)r.y + 30, 260, 14, DARKGRAY);
                DrawRectangle((int)r.x + 680, (int)r.y + 30, (int)(260 * (s.xp / s.nextXp)), 14, SKYBLUE);

                if (hov && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && player.perkPoints > 0 && s.perkLevel < 3) {
                    s.perkLevel++;
                    player.perkPoints--;
                    if (i == 4) { player.maxHp += 30.0f; player.hp += 30.0f; }
                    toast = "Изучен перк: " + s.perkName;
                    toastTimer = 3.0f;
                }
                y += 96;
            }
        }

        // --- ИНТЕРАКТИВНАЯ КАРТА МИРА (M) ---
        if (ui == GameUI::Map) {
            DrawRectangle(0, 0, W, H, {8, 12, 18, 225});
            DrawRU(res.font, "КАРТА МОРОЗНОГО ПРЕДЕЛА (клик по открытой локации — быстрое перемещение)", 60, 26, 25, GOLD);

            float mapSz = (float)std::min(W - 140, H - 120);
            Rectangle mapRec = { (W - mapSz) * 0.5f, 70.0f, mapSz, mapSz };
            DrawTexturePro(res.texTerrain, {0, 0, (float)res.texTerrain.width, (float)res.texTerrain.height},
                           mapRec, {0, 0}, 0.0f, WHITE);
            DrawRectangleLinesEx(mapRec, 2.0f, GOLD);

            auto worldToMap = [&](Vector3 p) -> Vector2 {
                float u = (p.x / WORLD_SIZE) + 0.5f;
                float v = (p.z / WORLD_SIZE) + 0.5f;
                return { mapRec.x + u * mapRec.width, mapRec.y + v * mapRec.height };
            };

            // Локации
            for (const auto& lm : landmarks) {
                Vector2 mp = worldToMap(lm.pos);
                Color mc = lm.discovered ? lm.markerCol : GRAY;
                DrawCircleV(mp, 8.0f, mc);
                DrawCircleLines((int)mp.x, (int)mp.y, 10.0f, BLACK);
                DrawRU(res.font, lm.name.c_str(), mp.x + 12, mp.y - 10, 18, lm.discovered ? WHITE : LIGHTGRAY);
                if (lm.discovered && Vector2Distance(GetMousePosition(), mp) < 18.0f && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    player.pos = { lm.pos.x, GetTerrainHeight(lm.pos.x, lm.pos.z) + 2.0f, lm.pos.z + 4.0f };
                    toast = "Быстрое перемещение: " + lm.name;
                    toastTimer = 3.0f;
                    setUI(GameUI::Playing);
                }
            }

            // Маркер игрока и квеста
            Vector2 pp = worldToMap(player.pos);
            DrawCircleV(pp, 7.0f, LIME);
            DrawRU(res.font, "Вы", pp.x + 10, pp.y - 8, 18, LIME);
            Vector2 qp = worldToMap(GetQuestMarkerPos(player));
            DrawCircleLines((int)qp.x, (int)qp.y, 14.0f, GOLD);
        }

        // --- ЖУРНАЛ ЗАДАНИЙ (J) ---
        if (ui == GameUI::Journal) {
            DrawRectangle(0, 0, W, H, {10, 12, 18, 220});
            DrawRU(res.font, "ЖУРНАЛ ЗАДАНИЙ — ОСНОВНОЙ СЮЖЕТ", 70, 50, 30, GOLD);
            const char* steps[] = {
                "Акт I: Встретиться с Ярлом Торвальдом в Морозном Пределе",
                "Акт II: Зачистить лагерь бандитов и забрать Древний Ключ из сундука",
                "Акт III: Победить Драугра-Военачальника и изучить Стену Слов в Кургане Ветров",
                "Акт IV: Одолеть Морозного Змея на Пике Дракона",
                "Эпилог: Вернуться к Ярлу Торвальду"
            };
            for (int i = 0; i < 5; ++i) {
                bool done = (player.questStage > i);
                bool curr = (player.questStage == i);
                Color c = done ? GREEN : (curr ? GOLD : GRAY);
                DrawRU(res.font, TextFormat("%s %s", done ? "[Выполнено]" : (curr ? "[Активно]  " : "[Закрыто]  "), steps[i]),
                       70, 120.0f + i * 54.0f, 22, c);
            }
        }

        // --- ДИАЛОГ С NPC ---
        if (ui == GameUI::Dialogue && activeNPC) {
            DrawRectangle(60, H - 250, W - 120, 220, {12, 15, 22, 235});
            DrawRectangleLines(60, H - 250, W - 120, 220, GOLD);
            DrawRU(res.font, TextFormat("%s (%s)", activeNPC->name.c_str(), activeNPC->role.c_str()), 84, (float)H - 234, 26, GOLD);

            std::string speech;
            if (activeNPC->name == "Ярл Торвальд") {
                if (player.questStage == 0) {
                    speech = "Путник! Над Пиком Дракона вновь пробудился Морозный Змей, а бандиты украли Древний Ключ Кургана.\n"
                             "Добудь ключ из их сундука к востоку, изучи Слово Силы в Кургане Ветров и срази чудовище!";
                } else if (player.questStage < 4) {
                    speech = "Как продвигаются поиски? Держи путь по золотому маркеру на компасе или открой карту [M].";
                } else if (player.questStage == 4) {
                    speech = "Невероятно! Ты одолел Морозного Змея и спас наш край! Отныне ты — истинный Довакин Морозного Предела!";
                } else {
                    speech = "Слава Довакину! Все земли северного предела в твоем распоряжении.";
                }
            } else {
                speech = "Если тупится клинок или кончились отмычки — могу выдать запас за скромную плату в 30 золота.";
            }
            DrawRU(res.font, speech.c_str(), 84, (float)H - 190, 21, WHITE);

            Rectangle btn1 = { 84.0f, (float)H - 96, 360.0f, 44.0f };
            DrawRectangleRec(btn1, CheckCollisionPointRec(GetMousePosition(), btn1) ? Color{70,85,110,230} : Color{35,42,58,230});
            DrawRectangleLinesEx(btn1, 1.0f, GOLD);

            if (activeNPC->name == "Ярл Торвальд") {
                const char* bTxt = (player.questStage == 0) ? "1. Принять задание (+3 отмычки, +100 з.)" :
                                   (player.questStage == 4) ? "1. Принять титул Довакина (Финал)" : "1. Я продолжу путь.";
                DrawRU(res.font, bTxt, btn1.x + 12, btn1.y + 10, 20, GOLD);
                if (CheckCollisionPointRec(GetMousePosition(), btn1) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    if (player.questStage == 0) {
                        player.questStage = 1;
                        player.gold += 100;
                        AddItem(player, { "lockpick", "Отмычка", "Нужна для взлома.", ItemType::Lockpick, 1, 3, GRAY });
                        toast = "Начато задание: Древний Ключ (лагерь бандитов на востоке)";
                        toastTimer = 4.5f;
                        setUI(GameUI::Playing);
                    } else if (player.questStage == 4) {
                        player.questStage = 5;
                        setUI(GameUI::Victory);
                    } else {
                        setUI(GameUI::Playing);
                    }
                }
            } else {
                DrawRU(res.font, "1. Купить 5 отмычек и 2 рулета (30 з.)", btn1.x + 12, btn1.y + 10, 20, GOLD);
                if (CheckCollisionPointRec(GetMousePosition(), btn1) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    if (player.gold >= 30) {
                        player.gold -= 30;
                        AddItem(player, { "lockpick", "Отмычка", "Нужна для взлома.", ItemType::Lockpick, 1, 5, GRAY });
                        AddItem(player, { "sweetroll", "Сладкий рулет", "+35 HP", ItemType::Food, 35, 2, {230,195,140,255} });
                        toast = "Куплено: 5 отмычек и 2 сладких рулета!";
                        toastTimer = 2.5f;
                    } else {
                        toast = "Недостаточно золота!";
                        toastTimer = 2.0f;
                    }
                    setUI(GameUI::Playing);
                }
            }
        }

        // --- UI ВЗЛОМА ЗАМКА ---
        if (ui == GameUI::Lockpicking && lockpick.target) {
            DrawRectangle(0, 0, W, H, {8, 10, 14, 215});
            DrawRU(res.font, TextFormat("ВЗЛОМ: %s  |  Отмычек: %d", lockpick.target->name.c_str(), CountLockpicks(player)),
                   W / 2.0f - 220, 48, 28, GOLD);
            DrawRU(res.font, "[A / D] — повернуть отмычку    [W / ПРОБЕЛ] — провернуть замок    [ESC] — выход",
                   W / 2.0f - 320, 92, 19, LIGHTGRAY);

            Vector2 center = { W * 0.5f, H * 0.54f };
            DrawCircleV(center, 130.0f, {55, 58, 66, 255});
            DrawCircleLines((int)center.x, (int)center.y, 130.0f, GOLD);
            DrawCircleV(center, 68.0f, {28, 30, 36, 255});

            // Замочная скважина (поворачивается при нажиме)
            float lr = (lockpick.lockTurn + lockpick.shake) * DEG2RAD;
            Vector2 k1 = { center.x + std::sin(lr) * 42.0f, center.y - std::cos(lr) * 42.0f };
            Vector2 k2 = { center.x - std::sin(lr) * 42.0f, center.y + std::cos(lr) * 42.0f };
            DrawLineEx(k1, k2, 14.0f, BLACK);

            // Отмычка
            float pr = (lockpick.pickAngle + lockpick.shake) * DEG2RAD;
            Vector2 tip = { center.x + std::sin(pr) * 115.0f, center.y - std::cos(pr) * 115.0f };
            DrawLineEx(center, tip, 5.0f, LIGHTGRAY);
            DrawCircleV(tip, 6.0f, GOLD);
        }

        // --- ЭКРАНЫ ПОБЕДЫ / ПОРАЖЕНИЯ ---
        if (ui == GameUI::GameOver) {
            DrawRectangle(0, 0, W, H, {40, 8, 8, 215});
            DrawRU(res.font, "ВЫ ПОГИБЛИ", W / 2.0f - 120, H / 2.0f - 60, 44, RED);
            DrawRU(res.font, "Нажмите [R], чтобы возродиться в Морозном Пределе", W / 2.0f - 230, H / 2.0f + 10, 22, WHITE);
            if (IsKeyPressed(KEY_R)) {
                player.hp = player.maxHp; player.mana = player.maxMana;
                player.pos = { -40.0f, GetTerrainHeight(-40.0f, 44.0f) + 2.0f, 44.0f };
                setUI(GameUI::Playing);
            }
        }
        if (ui == GameUI::Victory) {
            DrawRectangle(0, 0, W, H, {10, 18, 35, 220});
            DrawRU(res.font, "ПОБЕДА! ВЫ СТАЛИ ДОВАКИНОМ!", W / 2.0f - 260, H / 2.0f - 60, 40, GOLD);
            DrawRU(res.font, "Нажмите [ESC], чтобы продолжить свободное исследование мира", W / 2.0f - 280, H / 2.0f + 10, 22, WHITE);
        }

        // Уведомления
        if (toastTimer > 0.0f) {
            DrawRectangle(W / 2 - 340, H - 125, 680, 36, {12, 15, 22, 200});
            DrawRectangleLines(W / 2 - 340, H - 125, 680, 36, GOLD);
            DrawRU(res.font, toast.c_str(), W / 2.0f - 325, (float)H - 117, 19, GOLD);
        }

        DrawFPS(W - 92, 14);
        EndDrawing();
    }

    UnloadRenderTexture(res.shadowMap);
    UnloadShader(res.depthShader);
    UnloadShader(res.lightShader);
    CloseWindow();
    return 0;
}
