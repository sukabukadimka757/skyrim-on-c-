#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <gl/GL.h>
#include <gl/GLU.h>
#include <cmath>
#include <vector>
#include <string>
#include <cstdlib>
#include <ctime>
#include <algorithm>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "glu32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

const float PI = 3.14159265f;

struct Vec3 {
    float x, y, z;
    Vec3(float _x = 0, float _y = 0, float _z = 0) : x(_x), y(_y), z(_z) {}
    Vec3 operator+(const Vec3& o) const { return Vec3(x + o.x, y + o.y, z + o.z); }
    Vec3 operator-(const Vec3& o) const { return Vec3(x - o.x, y - o.y, z - o.z); }
    Vec3 operator*(float s) const { return Vec3(x * s, y * s, z * s); }
    float len() const { return std::sqrt(x * x + y * y + z * z); }
    Vec3 norm() const { float l = len(); return l > 0.0001f ? Vec3(x / l, y / l, z / l) : Vec3(); }
};

struct Enemy { Vec3 pos; float hp, cd, flash; bool alive; };
struct Fireball { Vec3 pos, vel; float life; bool active; };
struct Prop { Vec3 pos; float h, scale; int type; };

HDC hDC = NULL;
HWND hWnd = NULL;
bool running = true;
int screenW = 1280, screenH = 720;

Vec3 pPos(0, 2, 15);
float pVelY = 0, yaw = 0, pitch = 0;
bool onGround = true;

float hp = 100, magicka = 100, stamina = 100;
float swing = 0, dmgFlash = 0;
bool swinging = false;
int kills = 0, totalEnemies = 0;

std::vector<Enemy> enemies;
std::vector<Fireball> fireballs;
std::vector<Prop> props;

float getTerrain(float x, float z) {
    float d = std::sqrt(x * x + z * z);
    if (d < 14.0f) return 0.0f;
    float h = std::sin(x * 0.06f) * std::cos(z * 0.06f) * 3.5f + std::sin(x * 0.15f + z * 0.1f) * 1.2f;
    float b = (std::min)(1.0f, (d - 14.0f) / 10.0f);
    return h * b;
}

void initWorld() {
    std::srand((unsigned int)std::time(nullptr));
    enemies.clear(); fireballs.clear(); props.clear();

    for (int i = 0; i < 8; i++) {
        float a = i * (2.0f * PI / 8.0f);
        props.push_back({ Vec3(std::cos(a) * 11.0f, 0, std::sin(a) * 11.0f), (i % 2 == 0) ? 6.5f : 4.2f, 1.0f, (i % 2 == 0) ? 1 : 0 });
    }
    for (int i = 0; i < 80; i++) {
        float x = (std::rand() % 150) - 75.0f, z = (std::rand() % 150) - 75.0f;
        if (std::sqrt(x * x + z * z) < 16.0f) continue;
        props.push_back({ Vec3(x, getTerrain(x, z), z), 4.0f, 0.8f + (std::rand() % 60) / 100.0f, 2 });
    }
    std::vector<Vec3> spawns = { {0,0,-5}, {-6,0,-2}, {6,0,-2}, {-25,0,-20}, {28,0,-18}, {-22,0,25}, {25,0,22}, {0,0,-35} };
    for (auto& s : spawns) enemies.push_back({ Vec3(s.x, getTerrain(s.x, s.z), s.z), 60.0f, 0, 0, true });
    totalEnemies = (int)enemies.size();
}

void box(float w, float h, float d) {
    float x = w * 0.5f, y = h * 0.5f, z = d * 0.5f;
    glBegin(GL_QUADS);
    glNormal3f(0,0,1); glVertex3f(-x,-y,z); glVertex3f(x,-y,z); glVertex3f(x,y,z); glVertex3f(-x,y,z);
    glNormal3f(0,0,-1); glVertex3f(x,-y,-z); glVertex3f(-x,-y,-z); glVertex3f(-x,y,-z); glVertex3f(x,y,-z);
    glNormal3f(-1,0,0); glVertex3f(-x,-y,-z); glVertex3f(-x,-y,z); glVertex3f(-x,y,z); glVertex3f(-x,y,-z);
    glNormal3f(1,0,0); glVertex3f(x,-y,z); glVertex3f(x,-y,-z); glVertex3f(x,y,-z); glVertex3f(x,y,z);
    glNormal3f(0,1,0); glVertex3f(-x,y,z); glVertex3f(x,y,z); glVertex3f(x,y,-z); glVertex3f(-x,y,-z);
    glNormal3f(0,-1,0); glVertex3f(-x,-y,-z); glVertex3f(x,-y,-z); glVertex3f(x,-y,z); glVertex3f(-x,-y,z);
    glEnd();
}

void renderScene(float t) {
    for (int x = -22; x < 22; x++) {
        glBegin(GL_TRIANGLE_STRIP);
        for (int z = -22; z <= 22; z++) {
            for (int k = 0; k < 2; k++) {
                float wx = (x + k) * 4.0f, wz = z * 4.0f, wy = getTerrain(wx, wz);
                if (std::sqrt(wx * wx + wz * wz) < 13.0f) glColor3f(0.56f, 0.55f, 0.50f);
                else glColor3f(0.18f, 0.50f + (wy + 4.0f) * 0.04f, 0.12f);
                glNormal3f(0, 1, 0); glVertex3f(wx, wy, wz);
            }
        }
        glEnd();
    }

    for (auto& p : props) {
        glPushMatrix();
        glTranslatef(p.pos.x, p.pos.y, p.pos.z);
        if (p.type < 2) {
            glTranslatef(0, p.h * 0.5f, 0);
            glColor3f(0.75f, 0.73f, 0.66f); box(1.3f, p.h, 1.3f);
            if (p.type == 1) {
                glTranslatef(0, p.h * 0.5f + 0.8f + std::sin(t * 3.0f) * 0.2f, 0);
                glRotatef(t * 60.0f, 0, 1, 0);
                glColor3f(0.2f, 0.85f, 1.0f); box(0.5f, 0.9f, 0.5f);
            }
        } else {
            glScalef(p.scale, p.scale, p.scale);
            glTranslatef(0, 2.0f, 0); glColor3f(0.35f, 0.22f, 0.12f); box(0.7f, 4.0f, 0.7f);
            glTranslatef(0, 3.0f, 0); glColor3f(0.15f, 0.48f, 0.14f); box(3.4f, 2.8f, 3.4f);
            glTranslatef(0, 1.8f, 0); glColor3f(0.20f, 0.55f, 0.16f); box(2.2f, 2.0f, 2.2f);
        }
        glPopMatrix();
    }

    for (auto& e : enemies) {
        if (!e.alive) continue;
        glPushMatrix();
        glTranslatef(e.pos.x, e.pos.y, e.pos.z);
        Vec3 d = pPos - e.pos;
        glRotatef(std::atan2(d.x, d.z) * 180.0f / PI, 0, 1, 0);
        bool f = e.flash > 0;
        glColor3f(f ? 1.0f : 0.45f, f ? 0.3f : 0.18f, f ? 0.3f : 0.18f);
        glPushMatrix(); glTranslatef(0, 1.2f, 0); box(0.85f, 1.4f, 0.45f); glPopMatrix();
        glColor3f(f ? 1.0f : 0.82f, f ? 0.4f : 0.75f, f ? 0.4f : 0.65f);
        glPushMatrix(); glTranslatef(0, 2.15f, 0); box(0.45f, 0.45f, 0.45f); glPopMatrix();
        glColor3f(0.78f, 0.80f, 0.85f);
        glPushMatrix(); glTranslatef(0.6f, 1.3f, 0.4f); box(0.12f, 0.12f, 1.3f); glPopMatrix();
        glPopMatrix();
    }

    for (auto& fb : fireballs) {
        if (!fb.active) continue;
        glPushMatrix();
        glTranslatef(fb.pos.x, fb.pos.y, fb.pos.z);
        glColor3f(1.0f, 0.45f, 0.05f); box(0.4f, 0.4f, 0.4f);
        glPopMatrix();
    }
}

void renderWeaponAndHUD() {
    glClear(GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    gluPerspective(70.0, (double)screenW / screenH, 0.1, 100.0);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();

    float ang = std::sin(swing * PI) * 75.0f, drop = std::sin(swing * PI) * 0.25f;
    glTranslatef(0.55f - drop * 0.8f, -0.45f - drop, -0.9f);
    glRotatef(-20.0f - ang, 1, 0, 0); glRotatef(15.0f + ang * 0.5f, 0, 1, 0);
    glColor3f(0.35f, 0.2f, 0.1f); box(0.06f, 0.25f, 0.06f);
    glTranslatef(0, 0.15f, 0); glColor3f(0.85f, 0.7f, 0.2f); box(0.24f, 0.05f, 0.08f);
    glTranslatef(0, 0.48f, 0); glColor3f(0.82f, 0.85f, 0.90f); box(0.08f, 0.9f, 0.02f);

    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glOrtho(0, screenW, screenH, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING);

    if (dmgFlash > 0) {
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.8f, 0, 0, dmgFlash * 0.4f);
        glBegin(GL_QUADS); glVertex2f(0,0); glVertex2f((float)screenW,0); glVertex2f((float)screenW,(float)screenH); glVertex2f(0,(float)screenH); glEnd();
        glDisable(GL_BLEND);
    }

    float cx = screenW * 0.5f, cy = screenH * 0.5f;
    glColor3f(1, 1, 1);
    glBegin(GL_LINES); glVertex2f(cx-8,cy); glVertex2f(cx+8,cy); glVertex2f(cx,cy-8); glVertex2f(cx,cy+8); glEnd();

    auto bar = [&](float x, float pct, float r, float g, float b) {
        float y = screenH - 45.0f, w = 220.0f, h = 16.0f;
        glColor3f(0.1f, 0.1f, 0.1f);
        glBegin(GL_QUADS); glVertex2f(x-2,y-2); glVertex2f(x+w+2,y-2); glVertex2f(x+w+2,y+h+2); glVertex2f(x-2,y+h+2); glEnd();
        glColor3f(r, g, b);
        glBegin(GL_QUADS); glVertex2f(x,y); glVertex2f(x+w*pct,y); glVertex2f(x+w*pct,y+h); glVertex2f(x,y+h); glEnd();
    };
    bar(40.0f, magicka / 100.0f, 0.15f, 0.45f, 0.95f);
    bar(cx - 110.0f, hp / 100.0f, 0.85f, 0.15f, 0.15f);
    bar(screenW - 260.0f, stamina / 100.0f, 0.15f, 0.80f, 0.25f);

    glEnable(GL_DEPTH_TEST); glEnable(GL_LIGHTING);
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
}

void update(float dt) {
    magicka = (std::min)(100.0f, magicka + 8.0f * dt);
    stamina = (std::min)(100.0f, stamina + 14.0f * dt);
    hp = (std::min)(100.0f, hp + 2.0f * dt);
    if (dmgFlash > 0) dmgFlash -= dt;
    if (swinging) { swing += dt * 3.5f; if (swing >= 1.0f) { swing = 0; swinging = false; } }

    float ry = yaw * PI / 180.0f;
    Vec3 fwd(std::sin(ry), 0, -std::cos(ry)), rgt(std::cos(ry), 0, std::sin(ry)), mv;
    if (GetAsyncKeyState('W') & 0x8000) mv = mv + fwd;
    if (GetAsyncKeyState('S') & 0x8000) mv = mv - fwd;
    if (GetAsyncKeyState('D') & 0x8000) mv = mv + rgt;
    if (GetAsyncKeyState('A') & 0x8000) mv = mv - rgt;

    float spd = 8.0f;
    if ((GetAsyncKeyState(VK_SHIFT) & 0x8000) && stamina > 5.0f && mv.len() > 0.1f) { spd = 14.0f; stamina -= 20.0f * dt; }
    if (mv.len() > 0.01f) { mv = mv.norm() * spd * dt; pPos.x += mv.x; pPos.z += mv.z; }

    if ((GetAsyncKeyState(VK_SPACE) & 0x8000) && onGround) { pVelY = 7.5f; onGround = false; }
    pVelY -= 18.0f * dt; pPos.y += pVelY * dt;
    float gh = getTerrain(pPos.x, pPos.z);
    if (pPos.y <= gh) { pPos.y = gh; pVelY = 0; onGround = true; }

    for (auto& fb : fireballs) {
        if (!fb.active) continue;
        fb.pos = fb.pos + fb.vel * dt; fb.life -= dt;
        if (fb.life <= 0 || fb.pos.y < getTerrain(fb.pos.x, fb.pos.z)) { fb.active = false; continue; }
        for (auto& e : enemies) {
            if (!e.alive) continue;
            if ((fb.pos - (e.pos + Vec3(0, 1.3f, 0))).len() < 1.3f) {
                e.hp -= 45.0f; e.flash = 0.3f; fb.active = false;
                if (e.hp <= 0) { e.alive = false; kills++; }
                break;
            }
        }
    }

    for (auto& e : enemies) {
        if (!e.alive) continue;
        if (e.flash > 0) e.flash -= dt;
        if (e.cd > 0) e.cd -= dt;
        Vec3 toP = pPos - e.pos; toP.y = 0;
        float dist = toP.len();
        if (dist < 22.0f && dist > 2.0f) {
            Vec3 d = toP.norm(); e.pos.x += d.x * 4.5f * dt; e.pos.z += d.z * 4.5f * dt; e.pos.y = getTerrain(e.pos.x, e.pos.z);
        } else if (dist <= 2.2f && e.cd <= 0) {
            hp -= 14.0f; dmgFlash = 1.0f; e.cd = 1.3f;
            if (hp <= 0) { hp = magicka = stamina = 100.0f; pPos = Vec3(0, 0, 22); }
        }
    }

    std::string title = (kills >= totalEnemies)
        ? "ELDER SCROLLS C++ | QUEST COMPLETE! (" + std::to_string(kills) + "/" + std::to_string(totalEnemies) + ") [R - restart]"
        : "ELDER SCROLLS C++ | Clear Ruins (" + std::to_string(kills) + "/" + std::to_string(totalEnemies) + ") | LMB-Sword RMB-Fire";
    SetWindowTextA(hWnd, title.c_str());
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_CLOSE || (msg == WM_KEYDOWN && wp == VK_ESCAPE)) { running = false; PostQuitMessage(0); return 0; }
    if (msg == WM_SIZE) { screenW = LOWORD(lp); screenH = (std::max)(1, (int)HIWORD(lp)); glViewport(0, 0, screenW, screenH); return 0; }
    if (msg == WM_LBUTTONDOWN && !swinging && stamina >= 15.0f) {
        swinging = true; swing = 0; stamina -= 15.0f;
        Vec3 fwd(std::sin(yaw * PI / 180.0f), 0, -std::cos(yaw * PI / 180.0f));
        for (auto& e : enemies) {
            if (!e.alive) continue;
            Vec3 toE = e.pos - pPos; toE.y = 0;
            if (toE.len() < 3.6f) {
                Vec3 d = toE.norm();
                if (fwd.x * d.x + fwd.z * d.z > 0.5f) {
                    e.hp -= 30.0f; e.flash = 0.25f; e.pos = e.pos + d * 1.2f;
                    if (e.hp <= 0) { e.alive = false; kills++; }
                }
            }
        }
    }
    if (msg == WM_RBUTTONDOWN && magicka >= 25.0f) {
        magicka -= 25.0f;
        float ry = yaw * PI / 180.0f, rp = pitch * PI / 180.0f;
        Vec3 dir(std::sin(ry) * std::cos(rp), std::sin(rp), -std::cos(ry) * std::cos(rp));
        fireballs.push_back({ pPos + Vec3(0, 1.5f, 0) + dir * 0.8f, dir * 28.0f, 3.0f, true });
    }
    if (msg == WM_KEYDOWN && wp == 'R') { kills = 0; hp = magicka = stamina = 100.0f; pPos = Vec3(0, 0, 15); initWorld(); }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int) {
    WNDCLASSA wc = { CS_OWNDC, WndProc, 0, 0, hInst, 0, LoadCursor(0, IDC_ARROW), 0, 0, "ESCpp" };
    RegisterClassA(&wc);
    hWnd = CreateWindowExA(0, "ESCpp", "Elder Scrolls C++", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, screenW, screenH, 0, 0, hInst, 0);
    hDC = GetDC(hWnd);
    PIXELFORMATDESCRIPTOR pfd = { sizeof(pfd), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 24, 0,0,0,0,0,0,0,0,0,0,0,0, 24, 0,0, PFD_MAIN_PLANE, 0,0,0,0 };
    SetPixelFormat(hDC, ChoosePixelFormat(hDC, &pfd), &pfd);
    HGLRC hRC = wglCreateContext(hDC); wglMakeCurrent(hDC, hRC);

    glEnable(GL_DEPTH_TEST); glEnable(GL_LIGHTING); glEnable(GL_LIGHT0); glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_FOG);
    std::vector<float> fog = { 0.58f, 0.76f, 0.92f, 1.0f }, lDir = { 0.4f, 0.8f, 0.3f, 0.0f }, lAmb = { 0.35f, 0.38f, 0.42f, 1.0f }, lDif = { 0.95f, 0.92f, 0.82f, 1.0f };
    glFogfv(GL_FOG_COLOR, fog.data()); glFogi(GL_FOG_MODE, GL_LINEAR); glFogf(GL_FOG_START, 35.0f); glFogf(GL_FOG_END, 95.0f);
    glLightfv(GL_LIGHT0, GL_POSITION, lDir.data()); glLightfv(GL_LIGHT0, GL_AMBIENT, lAmb.data()); glLightfv(GL_LIGHT0, GL_DIFFUSE, lDif.data());

    ShowCursor(FALSE); initWorld();
    LARGE_INTEGER freq, last, cur; QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&last);
    float totalT = 0; MSG msg;

    while (running) {
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
        QueryPerformanceCounter(&cur);
        float dt = (std::min)(0.05f, (float)(cur.QuadPart - last.QuadPart) / freq.QuadPart);
        last = cur; totalT += dt;

        if (GetForegroundWindow() == hWnd) {
            RECT r; GetWindowRect(hWnd, &r);
            int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
            POINT pt; GetCursorPos(&pt);
            yaw += (pt.x - cx) * 0.15f;
            pitch = (std::max)(-85.0f, (std::min)(85.0f, pitch - (pt.y - cy) * 0.15f));
            SetCursorPos(cx, cy);
        }

        update(dt);
        glClearColor(0.55f, 0.75f, 0.95f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glMatrixMode(GL_PROJECTION); glLoadIdentity(); gluPerspective(70.0, (double)screenW / screenH, 0.1, 150.0);
        glMatrixMode(GL_MODELVIEW); glLoadIdentity();
        glRotatef(-pitch, 1, 0, 0); glRotatef(yaw, 0, 1, 0);
        glTranslatef(-pPos.x, -(pPos.y + 1.7f), -pPos.z);

        renderScene(totalT);
        renderWeaponAndHUD();
        SwapBuffers(hDC);
    }
    ShowCursor(TRUE); wglMakeCurrent(0, 0); wglDeleteContext(hRC); ReleaseDC(hWnd, hDC);
    return 0;
}
