#include <iostream>
#include <vector>
#include <string>
#include <windows.h>
#include <conio.h>
#include <ctime>
#include <fstream>
#include <thread>
#include <algorithm>
#include <cmath>

extern "C" BOOL WINAPI SetProcessDPIAware();

using namespace std;

const int GAME_LOGIC_WIDTH = 50;
const int GAME_LOGIC_HEIGHT = 30;

const int BLACK = 0;
const int BLUE = 1;
const int GREEN = 2;
const int CYAN = 3;
const int RED = 4;
const int MAGENTA = 5;
const int BROWN = 6;
const int LIGHTGRAY = 7;
const int DARKGRAY = 8;
const int LIGHTBLUE = 9;
const int LIGHTGREEN = 10;
const int LIGHTCYAN = 11;
const int LIGHTRED = 12;
const int LIGHTMAGENTA = 13;
const int YELLOW = 14;
const int WHITE = 15;

enum EnemyType
{
    NORMAL,
    ZIGZAG,
    TANK,
    KAMIKAZE,
    BOSS
};
enum GameDifficulty
{
    EASY = 1,
    HARD = 2
};

void CapFrameRate(DWORD frameStart)
{
    DWORD frameEnd = GetTickCount();
    DWORD frameDuration = frameEnd - frameStart;

    if (frameDuration < 33)
    {
        Sleep(33 - frameDuration);
    }
}

void SetupConsole()
{
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);

    // Set Font
    CONSOLE_FONT_INFOEX cfi;
    cfi.cbSize = sizeof(cfi);
    cfi.nFont = 0;
    cfi.dwFontSize.X = 12;
    cfi.dwFontSize.Y = 24;
    cfi.FontFamily = FF_DONTCARE;
    cfi.FontWeight = FW_NORMAL;
    wcscpy_s(cfi.FaceName, L"Consolas");
    SetCurrentConsoleFontEx(hConsole, FALSE, &cfi);

    // Hide Cursor
    CONSOLE_CURSOR_INFO cursorInfo = {1, FALSE};
    SetConsoleCursorInfo(hConsole, &cursorInfo);
}

//Graphic class
class GraphicsEngine{
private:
    int width;
    int height;
    HANDLE hConsole;
    CHAR_INFO *screenData;
    SMALL_RECT rect;

public:
    GraphicsEngine()
    {
        hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
        width = 0; 
        height = 0;
        screenData = nullptr;
        CheckResize();
    }

    ~GraphicsEngine()
    {
        if (screenData) delete[] screenData;
    }

    //Responsive logic
    void CheckResize()
    {
        CONSOLE_SCREEN_BUFFER_INFO csbi;
        if (GetConsoleScreenBufferInfo(hConsole, &csbi))
        {
            int currentW = csbi.srWindow.Right - csbi.srWindow.Left + 1;
            int currentH = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;

            // Only re-allocate if size changed
            if (currentW != width || currentH != height)
            {
                if (screenData) delete[] screenData;
                
                width = currentW;
                height = currentH;
                
                screenData = new CHAR_INFO[width * height];
                rect = {0, 0, (SHORT)(width - 1), (SHORT)(height - 1)};
                
                // Ensure buffer size matches window to prevent scrollbars if possible
                COORD coord = {(SHORT)width, (SHORT)height};
                SetConsoleScreenBufferSize(hConsole, coord);
            }
        }
    }

    int GetWidth() const { return width; }
    int GetHeight() const { return height; }

    void Clear(int color = 0){
        for (int i = 0; i < width * height; i++){
            screenData[i].Char.AsciiChar = ' ';
            screenData[i].Attributes = color;
        }
    }

    void Draw(int x, int y, char ch, int color){
        if (x < 0 || x >= width || y < 0 || y >= height) return;
        int index = y * width + x;
        screenData[index].Char.AsciiChar = ch;
        screenData[index].Attributes = color;
    }

    void DrawString(int x, int y, string text, int color){
        for (size_t i = 0; i < text.length(); i++){
            Draw(x + i, y, text[i], color);
        }
    }

    void DrawStringCentered(int y, string text, int color){
        int x = (width - (int)text.length()) / 2;
        DrawString(x, y, text, color);
    }

    void DrawBox(int left, int top, int w, int h, int color){
        if (w < 2) w = 2;
        if (h < 2) h = 2;
        
        // Clipping
        if (left + w > width) w = width - left;
        if (top + h > height) h = height - top;
        if (w <= 0 || h <= 0) return;

        int right = left + w - 1;
        int bottom = top + h - 1;

        Draw(left, top, (char)201, color);
        Draw(right, top, (char)187, color);
        Draw(left, bottom, (char)200, color);
        Draw(right, bottom, (char)188, color);

        for (int x = left + 1; x < right; x++)
        {
            Draw(x, top, (char)205, color);
            Draw(x, bottom, (char)205, color);
        }

        for (int y = top + 1; y < bottom; y++)
        {
            Draw(left, y, (char)186, color);
            Draw(right, y, (char)186, color);
        }
    }

    void DrawCenteredBox(int w, int h, int color, int *outLeft, int *outTop)
    {
        CheckResize(); // Ensure we have latest size
        
        if (w > width - 2) w = width - 2;
        if (h > height - 2) h = height - 2;

        int left = (width - w) / 2;
        int top = (height - h) / 2;

        DrawBox(left, top, w, h, color);

        if (outLeft) *outLeft = left;
        if (outTop) *outTop = top;
    }

    void PrintInBoxCenter(int boxLeft, int boxTop, int boxW, int relRow, string text, int color)
    {
        int maxlen = boxW - 2;
        string finalStr = text;
        if ((int)text.length() > maxlen)
        {
            finalStr = text.substr(0, maxlen - 3) + "...";
        }
        int x = (boxLeft + 1) + ((maxlen - (int)finalStr.length()) / 2);
        DrawString(x, boxTop + relRow, finalStr, color);
    }

    void Display()
    {
        COORD bufSize = {(SHORT)width, (SHORT)height};
        COORD bufCoord = {0, 0};
        WriteConsoleOutput(hConsole, screenData, bufSize, bufCoord, &rect);
    }
};

//Game object
struct Bullet{
    int x, y;
};
struct Enemy
{
    int x, y;
    double realX;
    int hp, maxHp;
    EnemyType type;
    int moveTimer;
    int dir;
};
struct Particle
{
    int x, y, life, color, dx, dy;
};
struct Star
{
    int x, y, speed, color;
};
struct PowerUp
{
    int x, y;
    char type;
};
struct Achievement
{
    string name;
    bool unlocked;
};


bool soundEnabled = true;
void PlaySoundEffect(int freq, int duration)
{
    if (!soundEnabled)
        return;
    thread([=]()
           { Beep(freq, duration); })
        .detach();
}

//main game class
class SpaceShooter{
private:
    GraphicsEngine graphics;
    int boardLeft, boardTop;
    int px, py;
    int score, highScore;
    int lives;
    bool running;
    int selectedDifficulty;
    int nextBossScore;
    int difficultyFactor;
    int bossesDefeated;
    int fireTimer, shieldTimer, tripleShotTimer;
    int shakeTimer, shakeOffsetX, shakeOffsetY;
    int comboCount, comboTimer;

    vector<Bullet> playerBullets;
    vector<Bullet> enemyBullets;
    vector<Enemy> enemies;
    vector<Particle> particles;
    vector<Star> stars;
    vector<PowerUp> powerUps;

    Achievement achFirstKill = {"First Blood", false};
    Achievement achBossSlayer = {"Boss Slayer", false};
    Achievement achSurvivor = {"Legend", false};

public:
    SpaceShooter() 
    {
        // Initial setup
        LoadSettings();
        LoadAchievements();
        InitStars();
        selectedDifficulty = HARD;
        ResetGame();
    }

    void LoadSettings()
    {
        ifstream file("settings.cfg");
        if (file.is_open())
        {
            if (!(file >> highScore >> soundEnabled))
            {
                highScore = 0;
                soundEnabled = true;
            }
            file.close();
        }
        else
        {
            highScore = 0;
            soundEnabled = true;
        }
    }

    void SaveSettings()
    {
        if (score > highScore)
            highScore = score;
        ofstream file("settings.cfg");
        if (file.is_open())
        {
            file << highScore << " " << soundEnabled;
            file.close();
        }
    }

    void LoadAchievements()
    {
        ifstream file("achievements.dat");
        if (file.is_open())
        {
            file >> achFirstKill.unlocked >> achBossSlayer.unlocked >> achSurvivor.unlocked;
            file.close();
        }
    }

    void SaveAchievements()
    {
        ofstream file("achievements.dat");
        if (file.is_open())
        {
            file << achFirstKill.unlocked << " " << achBossSlayer.unlocked << " " << achSurvivor.unlocked;
            file.close();
        }
    }

    void UnlockAchievement(Achievement &ach)
    {
        if (!ach.unlocked)
        {
            ach.unlocked = true;
            PlaySoundEffect(1500, 300);
            SaveAchievements();
        }
    }

    void InitStars()
    {
        stars.clear();
        for (int i = 0; i < 40; i++)
        {
            int s = 1 + rand() % 3;
            int c = (s == 1) ? DARKGRAY : (s == 2) ? LIGHTGRAY : WHITE;
            stars.push_back({rand() % GAME_LOGIC_WIDTH, rand() % GAME_LOGIC_HEIGHT, s, c});
        }
    }

    void ResetGame()
    {
        score = 0;
        lives = (selectedDifficulty == EASY) ? 5 : 3;
        fireTimer = 0;
        shieldTimer = 0;
        tripleShotTimer = 0;
        comboCount = 0;
        comboTimer = 0;
        shakeTimer = 0;
        shakeOffsetX = 0;
        shakeOffsetY = 0;
        running = true;
        nextBossScore = 500;
        bossesDefeated = 0;

        playerBullets.clear();
        enemyBullets.clear();
        enemies.clear();
        particles.clear();
        powerUps.clear();

        px = GAME_LOGIC_WIDTH / 2;
        py = GAME_LOGIC_HEIGHT - 3;
    }

    void TriggerShake(int duration)
    {
        if (shakeTimer < duration)
            shakeTimer = duration;
    }

    void CreateExplosion(int x, int y, int color)
    {
        particles.push_back({x, y, 5, color, -1, -1});
        particles.push_back({x, y, 5, color, 1, -1});
        particles.push_back({x, y, 5, color, -1, 1});
        particles.push_back({x, y, 5, color, 1, 1});
        particles.push_back({x, y, 6, WHITE, 0, -2});
    }

    bool IsColliding(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh){
        return (ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by);
    }

    void ProcessInput(){
        static bool pPressed = false;
        if (GetAsyncKeyState('P') & 0x8000)
        {
            if (!pPressed)
            {
                ShowPauseMenu();
                pPressed = true;
            }
        }
        else
            pPressed = false;
  
        if (!running)
            return;

        int speed = 1;

        if ((GetAsyncKeyState(VK_LEFT) & 0x8000) || (GetAsyncKeyState('A') & 0x8000))
            px -= speed;
        if ((GetAsyncKeyState(VK_RIGHT) & 0x8000) || (GetAsyncKeyState('D') & 0x8000))
            px += speed;
        if ((GetAsyncKeyState(VK_UP) & 0x8000) || (GetAsyncKeyState('W') & 0x8000))
            py -= speed;
        if ((GetAsyncKeyState(VK_DOWN) & 0x8000) || (GetAsyncKeyState('S') & 0x8000))
            py += speed;

        if (px < 2)
            px = 2;
        if (px > GAME_LOGIC_WIDTH - 3)
            px = GAME_LOGIC_WIDTH - 3;
        if (py < 2)
            py = 2;
        if (py > GAME_LOGIC_HEIGHT - 3)
            py = GAME_LOGIC_HEIGHT - 3;

        if ((GetAsyncKeyState(VK_SPACE) & 0x8000) && fireTimer <= 0)
        {
            playerBullets.push_back({px, py - 2});
            if (tripleShotTimer > 0)
            {
                playerBullets.push_back({px - 2, py - 1});
                playerBullets.push_back({px + 2, py - 1});
            }
            PlaySoundEffect(1000, 30);
            fireTimer = 5;
        }

        if (GetAsyncKeyState(VK_ESCAPE) & 0x8000)
            running = false;

        if (fireTimer > 0)
            fireTimer--;
        if (shieldTimer > 0)
            shieldTimer--;
        if (tripleShotTimer > 0)
            tripleShotTimer--;
        if (comboTimer > 0)
            comboTimer--;
        else
            comboCount = 0;
    }

    void UpdateLogic()
    {
        difficultyFactor = score / 250;

        if (shakeTimer > 0)
        {
            shakeOffsetX = (rand() % 3) - 1;
            shakeOffsetY = (rand() % 3) - 1;
            shakeTimer--;
        }
        else
        {
            shakeOffsetX = 0;
            shakeOffsetY = 0;
        }

        for (auto &s : stars)
        {
            s.y += s.speed;
            if (s.y >= GAME_LOGIC_HEIGHT)
            {
                s.y = 0;
                s.x = rand() % GAME_LOGIC_WIDTH;
            }
        }

        for (int i = particles.size() - 1; i >= 0; i--)
        {
            particles[i].x += particles[i].dx;
            particles[i].y += particles[i].dy;
            particles[i].life--;
            if (particles[i].life <= 0 || particles[i].y >= GAME_LOGIC_HEIGHT || particles[i].y < 0)
                particles.erase(particles.begin() + i);
        }

        for (int i = playerBullets.size() - 1; i >= 0; i--)
        {
            playerBullets[i].y--;
            if (playerBullets[i].y < 0)
                playerBullets.erase(playerBullets.begin() + i);
        }

        for (int i = enemyBullets.size() - 1; i >= 0; i--)
        {
            enemyBullets[i].y++;
            if (IsColliding(enemyBullets[i].x, enemyBullets[i].y, 1, 1, px - 1, py - 1, 3, 2))
            {
                if (shieldTimer <= 0)
                {
                    lives--;
                    TriggerShake(6);
                    PlaySoundEffect(200, 300);
                    CreateExplosion(px, py, RED);
                    if (lives <= 0)
                        running = false;
                    else
                        shieldTimer = 50;
                }
                enemyBullets.erase(enemyBullets.begin() + i);
                continue;
            }
            if (enemyBullets[i].y >= GAME_LOGIC_HEIGHT)
                enemyBullets.erase(enemyBullets.begin() + i);
        }

        for (int i = powerUps.size() - 1; i >= 0; i--)
        {
            powerUps[i].y++;
            if (IsColliding(powerUps[i].x, powerUps[i].y, 1, 1, px - 1, py - 1, 3, 3))
            {
                if (powerUps[i].type == 'S')
                {
                    shieldTimer = 300;
                    PlaySoundEffect(2000, 100);
                }
                if (powerUps[i].type == 'T')
                {
                    tripleShotTimer = 300;
                    PlaySoundEffect(2000, 100);
                }
                powerUps.erase(powerUps.begin() + i);
            }
            else if (powerUps[i].y >= GAME_LOGIC_HEIGHT)
                powerUps.erase(powerUps.begin() + i);
        }

        // SPAWNING SYSTEM
        bool bossExists = false;
        for (auto &e : enemies)
            if (e.type == BOSS)
                bossExists = true;

        if (score >= nextBossScore && !bossExists)
        {
            if (enemies.empty())
            {
                int baseHp = 60;
                int scaling = (score / 200) * 10;
                int diffMod = (selectedDifficulty == HARD) ? 50 : 0;
                int bossHp = baseHp + scaling + diffMod;
                enemies.push_back({GAME_LOGIC_WIDTH / 2, 4, (double)GAME_LOGIC_WIDTH / 2, bossHp, bossHp, BOSS, 0, 1});
                PlaySoundEffect(100, 800);
            }
        }
        else if (!bossExists)
        {
            int baseRate = (selectedDifficulty == EASY) ? 25 : 15;
            int spawnRate = max(5, baseRate - (difficultyFactor / 2));
            if (rand() % spawnRate == 0)
            {
                int r = rand() % 100;
                EnemyType t = NORMAL;
                int hp = 1;
                if (r < 15)
                {
                    t = TANK;
                    hp = 4;
                }
                else if (r < 35)
                    t = ZIGZAG;
                else if (r < 45)
                    t = KAMIKAZE;
                
                // Spawn position adjustment to keep big enemies inside screen
                int margin = (t == TANK) ? 4 : 2;
                int spawnX = margin + rand() % (GAME_LOGIC_WIDTH - (margin * 2));
                
                enemies.push_back({spawnX, 0, (double)spawnX, hp, hp, t, 0, 0});
            }
        }

        for (int i = enemies.size() - 1; i >= 0; i--)
        {
            enemies[i].moveTimer++;
            if (enemies[i].type == BOSS)
            {
                if (enemies[i].moveTimer % 2 == 0)
                    enemies[i].x += enemies[i].dir;
                if (enemies[i].x > GAME_LOGIC_WIDTH - 6)
                    enemies[i].dir = -1;
                if (enemies[i].x < 6)
                    enemies[i].dir = 1;

                int shootRate = (selectedDifficulty == HARD) ? 15 : 25;
                if (rand() % shootRate == 0)
                    enemyBullets.push_back({enemies[i].x, enemies[i].y + 3});
                if (rand() % (shootRate * 2) == 0)
                {
                    enemyBullets.push_back({enemies[i].x - 3, enemies[i].y + 2});
                    enemyBullets.push_back({enemies[i].x + 3, enemies[i].y + 2});
                }
            }
            else if (enemies[i].type == ZIGZAG)
            {
                enemies[i].y++;
                enemies[i].realX += sin(enemies[i].y * 0.4) * 1.5;
                enemies[i].x = (int)enemies[i].realX;
                if (enemies[i].x < 2) enemies[i].x = 2;
                if (enemies[i].x > GAME_LOGIC_WIDTH - 3) enemies[i].x = GAME_LOGIC_WIDTH - 3;
            }
            else if (enemies[i].type == TANK)
            {
                if (enemies[i].moveTimer % 2 == 0)
                    enemies[i].y++;
            }
            else if (enemies[i].type == KAMIKAZE)
            {
                enemies[i].y++;
                if (enemies[i].x < px)
                    enemies[i].x++;
                else if (enemies[i].x > px)
                    enemies[i].x--;
            }
            else // NORMAL
            {
                enemies[i].y++;
                if (selectedDifficulty == HARD && rand() % 60 == 0)
                    enemyBullets.push_back({enemies[i].x, enemies[i].y + 2});
            }

            // === HITBOXES ===
            int eW, eH;
            if (enemies[i].type == BOSS) { eW = 9; eH = 4; }
            else if (enemies[i].type == TANK) { eW = 5; eH = 3; }
            else { eW = 3; eH = 2; } 

            // Player vs Enemy Collision
            if (IsColliding(px - 1, py - 1, 3, 2, enemies[i].x - (eW / 2), enemies[i].y, eW, eH))
            {
                if (shieldTimer <= 0)
                {
                    lives--;
                    TriggerShake(15);
                    CreateExplosion(px, py, RED);
                    PlaySoundEffect(200, 300);
                    if (lives <= 0)
                        running = false;
                    else
                        shieldTimer = 50;
                }
                if (enemies[i].type != BOSS)
                {
                    CreateExplosion(enemies[i].x, enemies[i].y, RED);
                    enemies.erase(enemies.begin() + i);
                    continue;
                }
            }

            // Bullet vs Enemy Collision
            bool hit = false;
            for (int j = playerBullets.size() - 1; j >= 0; j--)
            {
                int bx = playerBullets[j].x;
                int by = playerBullets[j].y;
                int ex = enemies[i].x;
                int ey = enemies[i].y;
                
                int enemyHitW, enemyHitH, enemyOffsetX;
                if (enemies[i].type == BOSS) {
                    enemyHitW = 9; enemyHitH = 4; enemyOffsetX = 4;
                } else if (enemies[i].type == TANK) {
                    enemyHitW = 5; enemyHitH = 3; enemyOffsetX = 2;
                } else {
                    enemyHitW = 3; enemyHitH = 2; enemyOffsetX = 1;
                }

                if (IsColliding(bx, by, 1, 1, ex - enemyOffsetX, ey, enemyHitW, enemyHitH))
                {
                    enemies[i].hp--;
                    playerBullets.erase(playerBullets.begin() + j);
                    if (enemies[i].hp <= 0)
                    {
                        int pts = (enemies[i].type == BOSS ? 1000 : 10);
                        if (enemies[i].type == TANK) pts = 30;
                        comboCount++;
                        comboTimer = 50;
                        score += pts + (comboCount * 5);
                        PlaySoundEffect(600 + (comboCount * 50), 50);
                        CreateExplosion(enemies[i].x, enemies[i].y, (enemies[i].type == BOSS ? RED : YELLOW));
                        UnlockAchievement(achFirstKill);
                        if (score >= 1000)
                            UnlockAchievement(achSurvivor);
                        if (rand() % 10 == 0)
                            powerUps.push_back({enemies[i].x, enemies[i].y, (rand() % 2 == 0 ? 'S' : 'T')});
                        if (enemies[i].type == BOSS)
                        {
                            UnlockAchievement(achBossSlayer);
                            TriggerShake(25);
                            nextBossScore += 800 + (bossesDefeated * 200);
                            bossesDefeated++;
                        }
                        enemies.erase(enemies.begin() + i);
                        hit = true;
                    }
                    break;
                }
            }
            if (hit)
                continue;
            if (enemies[i].y >= GAME_LOGIC_HEIGHT)
                enemies.erase(enemies.begin() + i);
        }
    }

    void Render()
    {
        // 1. Check for Resize and Update Buffer
        graphics.CheckResize();
        graphics.Clear(0);

        // 2. Calculate Center Position Based on Current Window Size
        boardLeft = (graphics.GetWidth() - GAME_LOGIC_WIDTH) / 2;
        boardTop = (graphics.GetHeight() - GAME_LOGIC_HEIGHT) / 2;

        int ox = boardLeft;
        int oy = boardTop;
        int sx = shakeOffsetX;
        int sy = shakeOffsetY;

        // Draw Border
        graphics.DrawBox(ox - 1, oy - 1, GAME_LOGIC_WIDTH + 2, GAME_LOGIC_HEIGHT + 2, LIGHTBLUE);
        graphics.DrawString(ox + 2, oy - 1, " SPACE HUNTER ", WHITE);

        string scoreText = "SCORE: " + to_string(score);
        graphics.DrawString(ox, oy - 2, scoreText, YELLOW);

        string livesText = "";
        for (int k = 0; k < lives; k++)
            livesText += "\3 ";
        graphics.DrawString(ox + GAME_LOGIC_WIDTH - (lives * 2), oy - 2, livesText, (lives > 1 ? LIGHTRED : RED));

        auto GDraw = [&](int x, int y, char c, int col)
        {
            graphics.Draw(ox + x + sx, oy + y + sy, c, col);
        };

        for (auto &s : stars)
            GDraw(s.x, s.y, '.', s.color);
        for (auto &p : powerUps)
            GDraw(p.x, p.y, p.type, (p.type == 'S' ? LIGHTCYAN : LIGHTMAGENTA));

        // === ENEMY RENDERING ===
        for (auto &e : enemies)
        {
            if (e.type == BOSS)
            {
                GDraw(e.x, e.y, 'V', MAGENTA);
                GDraw(e.x - 1, e.y, '[', LIGHTMAGENTA);
                GDraw(e.x + 1, e.y, ']', LIGHTMAGENTA);
                GDraw(e.x - 2, e.y, '=', RED);
                GDraw(e.x + 2, e.y, '=', RED);
                GDraw(e.x - 3, e.y, '<', RED);
                GDraw(e.x + 3, e.y, '>', RED);
                
                GDraw(e.x, e.y+1, '#', DARKGRAY);
                GDraw(e.x - 2, e.y+1, '/', DARKGRAY);
                GDraw(e.x + 2, e.y+1, '\\', DARKGRAY);
                GDraw(e.x - 3, e.y+1, '/', DARKGRAY);
                GDraw(e.x + 3, e.y+1, '\\', DARKGRAY);

                GDraw(e.x, e.y+2, 'v', RED);
                GDraw(e.x - 3, e.y+2, 'V', RED);
                GDraw(e.x + 3, e.y+2, 'V', RED);

                // Health Bar
                int barLen = 20;
                float pct = (float)e.hp / (float)e.maxHp;
                int fill = (int)(pct * barLen);
                string bossTxt = "BOSS: " + to_string((int)(pct * 100)) + "%";
                int txtX = ox + (GAME_LOGIC_WIDTH / 2) - (bossTxt.length() / 2);
                graphics.DrawString(txtX, oy + 2, bossTxt, LIGHTRED);
                int barStartX = ox + (GAME_LOGIC_WIDTH - barLen) / 2;
                for (int b = 0; b < barLen; b++)
                {
                    graphics.Draw(barStartX + b, oy + 3, (b < fill ? 219 : 176), (b < fill ? RED : DARKGRAY));
                }
            }
            else if (e.type == TANK)
            {
                GDraw(e.x, e.y, '^', BROWN);
                GDraw(e.x-1, e.y, '-', BROWN); GDraw(e.x+1, e.y, '-', BROWN);
                GDraw(e.x-2, e.y, '.', BROWN); GDraw(e.x+2, e.y, '.', BROWN);
                GDraw(e.x, e.y+1, '#', DARKGRAY);
                GDraw(e.x-1, e.y+1, '#', DARKGRAY); GDraw(e.x+1, e.y+1, '#', DARKGRAY);
                GDraw(e.x-2, e.y+1, '(', BROWN); GDraw(e.x+2, e.y+1, ')', BROWN);
                GDraw(e.x-1, e.y+2, '`', BROWN); GDraw(e.x+1, e.y+2, '`', BROWN);
                GDraw(e.x, e.y+2, '"', BROWN);
            }
            else if (e.type == ZIGZAG)
            {
                GDraw(e.x, e.y, '.', YELLOW);
                GDraw(e.x-1, e.y, '\\', YELLOW); GDraw(e.x+1, e.y, '/', YELLOW);
                GDraw(e.x, e.y+1, '^', LIGHTGREEN);
                GDraw(e.x-1, e.y+1, '-', LIGHTGREEN); GDraw(e.x+1, e.y+1, '-', LIGHTGREEN);
            }
            else if (e.type == KAMIKAZE)
            {
                GDraw(e.x-1, e.y, '!', LIGHTRED); GDraw(e.x+1, e.y, '!', LIGHTRED);
                GDraw(e.x, e.y+1, 'V', RED);
            }
            else // NORMAL
            {
                GDraw(e.x, e.y, 'o', LIGHTGREEN);
                GDraw(e.x-1, e.y, '\\', LIGHTGREEN); GDraw(e.x+1, e.y, '/', LIGHTGREEN);
                GDraw(e.x, e.y+1, 'v', GREEN);
            }
        }

        for (auto &b : playerBullets)
            GDraw(b.x, b.y, '|', YELLOW);
        for (auto &b : enemyBullets)
            GDraw(b.x, b.y, '*', LIGHTRED);
        for (auto &p : particles)
            GDraw(p.x, p.y, (p.life % 2 ? '*' : '+'), p.color);

        int pc = (shieldTimer > 0 ? CYAN : LIGHTCYAN);
        GDraw(px, py - 1, 'A', pc);
        GDraw(px, py, 'O', pc);
        GDraw(px - 1, py, '(', LIGHTBLUE);
        GDraw(px + 1, py, ')', LIGHTBLUE);
        GDraw(px - 1, py + 1, '^', YELLOW);
        GDraw(px + 1, py + 1, '^', YELLOW);

        graphics.DrawStringCentered(graphics.GetHeight() - 2, "@2026 Space Hunter Ultimate", DARKGRAY);
    }

    void ShowCredits()
    {
        string credits[] = {
            "S P A C E   H U N T E R", "",
            "Lead Developer", "Junayed Ahmed", "",
            "Game Design", "Junayed Ahmed", "",
            "Special Thanks", "Mohammad Mahmudur Rahman", "",
            "Engine", "ConsoleGFX v2.0", "",
            "Thanks for Playing!"};

        int totalLines = 14;
        // Start scrolling from bottom
        int yScroll = graphics.GetHeight(); 

        int scrollTimer = 0;
        int scrollSpeedDelay = 3;

        while (true)
        {
            DWORD start = GetTickCount();
            graphics.CheckResize();
            graphics.Clear();

            // Center Background stars
            boardLeft = (graphics.GetWidth() - GAME_LOGIC_WIDTH) / 2;
            boardTop = (graphics.GetHeight() - GAME_LOGIC_HEIGHT) / 2;

            for (auto &s : stars)
                graphics.Draw(s.x + boardLeft, s.y + boardTop, '.', s.color);

            int left, top;
            graphics.DrawCenteredBox(40, 20, LIGHTBLUE, &left, &top);

            for (int i = 0; i < totalLines; i++)
            {
                int yPos = yScroll + (i * 2);
                if (yPos > top + 1 && yPos < top + 19)
                {
                    int color = WHITE;
                    if (i == 0)
                        color = LIGHTCYAN;
                    else if (credits[i] == "Junayed Ahmed")
                        color = LIGHTBLUE;
                    else if (credits[i] == "Mohammad Mahmudur Rahman")
                        color = GREEN;
                    else if (credits[i] == "Special Thanks")
                        color = YELLOW;

                    graphics.PrintInBoxCenter(left, top, 40, yPos - top, credits[i], color);
                }
            }

            scrollTimer++;
            if (scrollTimer >= scrollSpeedDelay)
            {
                yScroll--;
                scrollTimer = 0;
            }

            if (yScroll < top - (totalLines * 2))
                yScroll = top + 18;

            graphics.DrawStringCentered(top + 21, "[PRESS SPACE TO RETURN]", YELLOW);
            graphics.Display();

            if ((GetAsyncKeyState(VK_SPACE) & 0x8000))
                break;
            CapFrameRate(start);
        }
    }

    void ShowPauseMenu()
    {
        int left, top;
        string opts[] = {"RESUME", "RESTART", "SOUND: " + string(soundEnabled ? "ON" : "OFF"), "EXIT"};
        int sel = 0;
        while (true)
        {
            DWORD start = GetTickCount();
            // Reuse Render to show game in bg, then overlay box
            Render(); 
            graphics.DrawCenteredBox(30, 11, WHITE, &left, &top);
            graphics.PrintInBoxCenter(left, top, 30, 2, "PAUSED", YELLOW);
            for (int i = 0; i < 4; i++)
            {
                string txt = (i == sel ? ">> " + opts[i] + " <<" : opts[i]);
                graphics.PrintInBoxCenter(left, top, 30, 4 + i, txt, (i == sel ? LIGHTGREEN : LIGHTGRAY));
            }
            graphics.Display();

            if (_kbhit())
            {
                int key = _getch();
                if (key == 224)
                {
                    key = _getch();
                    if (key == 72)
                    {
                        sel--;
                        if (sel < 0) sel = 3;
                        PlaySoundEffect(600, 20);
                    }
                    else if (key == 80)
                    {
                        sel++;
                        if (sel > 3) sel = 0;
                        PlaySoundEffect(600, 20);
                    }
                }
                else if (key == 13)
                {
                    PlaySoundEffect(1000, 100);
                    if (sel == 0) break;
                    if (sel == 1) { ResetGame(); break; }
                    if (sel == 2) {
                        soundEnabled = !soundEnabled;
                        opts[2] = "SOUND: " + string(soundEnabled ? "ON" : "OFF");
                        SaveSettings();
                    }
                    if (sel == 3) { running = false; break; }
                }
            }
            CapFrameRate(start);
        }
    }

    void LoadingScreen()
    {
        graphics.CheckResize();
        graphics.Clear();
        int left, top;
        graphics.DrawCenteredBox(50, 9, LIGHTBLUE, &left, &top);
        graphics.PrintInBoxCenter(left, top, 50, 3, "PLEASE WAIT", LIGHTCYAN);
        graphics.PrintInBoxCenter(left, top, 50, 4, "LOADING GAME...", WHITE);
        for (int i = 0; i < 40; i++)
        {
            graphics.Draw(left + 5 + i, top + 6, (char)219, YELLOW);
            graphics.Display();
            Sleep(15);
        }
        Sleep(200);
    }

    int SelectDifficulty()
    {
        int left, top;
        string options[3] = {"EASY MODE", "HARD MODE", "BACK"};
        string desc[3] = {"5 Lives, Passive Enemies", "3 Lives, Bullet Hell", "Return to Menu"};
        int selection = 0;
        while (_kbhit()) _getch();
        while (true)
        {
            DWORD start = GetTickCount();
            graphics.CheckResize();
            graphics.Clear();
            graphics.DrawCenteredBox(50, 15, DARKGRAY, &left, &top);
            graphics.PrintInBoxCenter(left, top, 50, 2, "SELECT DIFFICULTY", LIGHTCYAN);
            for (int i = 0; i < 3; i++)
            {
                int y = 5 + (i * 3);
                if (i == selection)
                {
                    graphics.PrintInBoxCenter(left, top, 50, y, ">> " + options[i] + " <<", LIGHTGREEN);
                    graphics.PrintInBoxCenter(left, top, 50, y + 1, desc[i], YELLOW);
                }
                else
                {
                    graphics.PrintInBoxCenter(left, top, 50, y, options[i], LIGHTGRAY);
                }
            }
            graphics.Display();
            if (_kbhit())
            {
                int key = _getch();
                if (key == 224)
                {
                    key = _getch();
                    if (key == 72)
                    {
                        selection--;
                        if (selection < 0) selection = 2;
                        PlaySoundEffect(600, 20);
                    }
                    else if (key == 80)
                    {
                        selection++;
                        if (selection > 2) selection = 0;
                        PlaySoundEffect(600, 20);
                    }
                }
                else if (key == 13 || key == 32)
                {
                    PlaySoundEffect(1000, 100);
                    if (selection == 0) return EASY;
                    if (selection == 1) return HARD;
                    if (selection == 2) return 0;
                }
            }
            CapFrameRate(start);
        }
    }

    void ShowMenu()
    {
        bool inMenu = true;
        int selection = 0;
        string options[4] = {"START GAME", "HOW TO PLAY", "CREDITS", "EXIT"};
        while (_kbhit()) _getch();
        while (inMenu)
        {
            DWORD start = GetTickCount();
            graphics.CheckResize();
            graphics.Clear();
            int left, top;
            graphics.DrawCenteredBox(60, 20, LIGHTBLUE, &left, &top);
            graphics.PrintInBoxCenter(left, top, 60, 2, "====================================", LIGHTBLUE);
            graphics.PrintInBoxCenter(left, top, 60, 3, "   S P A C E   H U N T E R    ", LIGHTCYAN);
            graphics.PrintInBoxCenter(left, top, 60, 4, "====================================", LIGHTBLUE);
            for (int i = 0; i < 4; i++)
            {
                string txt = (i == selection) ? ">> " + options[i] + " <<" : options[i];
                graphics.PrintInBoxCenter(left, top, 60, 7 + (i * 2), txt, (i == selection ? YELLOW : LIGHTGRAY));
            }
            graphics.PrintInBoxCenter(left, top, 60, 16, "High Score: " + to_string(highScore), YELLOW);
            
            int achStartX = left + (60 / 2) - 3;
            graphics.Draw(achStartX, top + 18, (char)4, (achFirstKill.unlocked ? GREEN : DARKGRAY));
            graphics.Draw(achStartX + 2, top + 18, (char)4, (achBossSlayer.unlocked ? GREEN : DARKGRAY));
            graphics.Draw(achStartX + 4, top + 18, (char)4, (achSurvivor.unlocked ? GREEN : DARKGRAY));
            
            graphics.DrawStringCentered(graphics.GetHeight() - 2, "@2026 Developed by Junayed Ahmed", DARKGRAY);
            graphics.Display();
            
            if (_kbhit())
            {
                int key = _getch();
                if (key == 224)
                {
                    key = _getch();
                    if (key == 72)
                    {
                        selection--;
                        if (selection < 0) selection = 3;
                        PlaySoundEffect(600, 20);
                    }
                    else if (key == 80)
                    {
                        selection++;
                        if (selection > 3) selection = 0;
                        PlaySoundEffect(600, 20);
                    }
                }
                else if (key == 13 || key == 32)
                {
                    PlaySoundEffect(1000, 100);
                    if (selection == 0)
                    {
                        LoadingScreen();
                        int diff = SelectDifficulty();
                        if (diff != 0)
                        {
                            selectedDifficulty = diff;
                            inMenu = false;
                        }
                    }
                    else if (selection == 1)
                    {
                        LoadingScreen();
                        while (true)
                        {
                            DWORD hStart = GetTickCount();
                            graphics.CheckResize();
                            graphics.Clear();
                            graphics.DrawCenteredBox(50, 15, WHITE, &left, &top);
                            graphics.PrintInBoxCenter(left, top, 50, 3, "CONTROLS", YELLOW);
                            graphics.PrintInBoxCenter(left, top, 50, 6, "Move: ARROW KEYS / WASD", WHITE);
                            graphics.PrintInBoxCenter(left, top, 50, 8, "Shoot: SPACEBAR", WHITE);
                            graphics.PrintInBoxCenter(left, top, 50, 10, "Pause: P", WHITE);
                            graphics.PrintInBoxCenter(left, top, 50, 13, "Press ANY KEY to Return", LIGHTGRAY);
                            graphics.Display();
                            if (_kbhit())
                            {
                                _getch();
                                break;
                            }
                            CapFrameRate(hStart);
                        }
                    }
                    else if (selection == 2)
                    {
                        ShowCredits();
                    }
                    else if (selection == 3)
                    {
                        LoadingScreen();
                        graphics.Clear();
                        exit(0);
                    }
                }
            }
            CapFrameRate(start);
        }
    }

    bool GameOver()
    {
        SaveSettings();
        PlaySoundEffect(150, 500);
        int selection = 0;
        while (true)
        {
            DWORD start = GetTickCount();
            graphics.CheckResize();
            graphics.Clear();
            int cy = graphics.GetHeight() / 2;
            
            graphics.DrawStringCentered(cy - 5, "G A M E   O V E R", RED);
            graphics.DrawStringCentered(cy - 2, "Final Score: " + to_string(score), YELLOW);
            if (score >= highScore)
                graphics.DrawStringCentered(cy - 1, "NEW HIGH SCORE!", LIGHTGREEN);
            
            if (selection == 0)
                graphics.DrawStringCentered(cy + 4, ">> TRY AGAIN <<", LIGHTGREEN);
            else
                graphics.DrawStringCentered(cy + 4, "   TRY AGAIN   ", LIGHTGRAY);
            
            if (selection == 1)
                graphics.DrawStringCentered(cy + 6, ">> EXIT GAME <<", LIGHTRED);
            else
                graphics.DrawStringCentered(cy + 6, "   EXIT GAME   ", LIGHTGRAY);
            
            graphics.Display();
            
            if (_kbhit())
            {
                int key = _getch();
                if (key == 224)
                {
                    key = _getch();
                    if (key == 72 || key == 80)
                        selection = !selection;
                }
                else if (key == 13)
                    return (selection == 0);
            }
            CapFrameRate(start);
        }
    }

    void Start()
    {
        LoadingScreen();
        bool playAgain = true;
        while (playAgain)
        {
            ShowMenu();
            ResetGame();
            while (running)
            {
                DWORD start = GetTickCount();
                ProcessInput();
                UpdateLogic();
                Render(); 
                graphics.Display();
                CapFrameRate(start);
            }
            playAgain = GameOver();
        }
    }
};

int main(){
    SetProcessDPIAware();
    SetupConsole();
    SetConsoleTitleA("Space Hunter Pro ");
    srand(static_cast<unsigned int>(time(0)));

    SpaceShooter game;
    game.Start();

    return 0;
}


// Build command: g++ *.cpp -O2 -static -static-libgcc -static-libstdc++ -o SpaceHunter.exe