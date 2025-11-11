
#include <GLFW/glfw3.h>
#include <cmath>
#include <vector>
#include <cstdlib>
#include <ctime>
#include <algorithm>
#include <iostream>
#include <string>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

const int BOARD_SIZE = 7;
const int WINDOW_SIZE = 800;
const float BOARD_VIS_SIZE = 1.6f;
const float HOVER_SPEED = 8.0f;
const float FADE_SPEED = 6.0f;
const float BREAK_DURATION = 0.24f;
const int PARTICLES_PER_BREAK = 5;
const float SWAP_DURATION = 0.18f;

enum Shape { NONE = -1, CIRCLE = 0, SQUARE = 1, TRIANGLE = 2, STAR = 3, HEXAGON = 4 };
enum BombType { BOMB_NONE = 0, BOMB_ROW = 1, BOMB_COL = 2, BOMB_COLOR = 3 };
enum ToolType { TOOL_NONE = 0, TOOL_BOMB = 1, TOOL_HAMMER = 2 };

struct Col { float r, g, b; };

struct Particle {
    float x, y, vx, vy;
    float life, maxLife;
    float size;
};

struct Cell {
    Shape shape = NONE;
    Col color = { 0,0,0 };
    float hover = 0.0f;
    bool targetHover = false;
    bool selected = false;
    bool matched = false;
    float vanish = 0.0f;
    bool dying = false;
    float deathTimer = 0.0f;
    float scale = 1.0f;
    BombType bomb = BOMB_NONE;
   
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    bool isMoving = false;
    float moveTimer = 0.0f;
};


static Cell board[BOARD_SIZE][BOARD_SIZE];
static std::vector<Particle> particles;

const Col COLOR_CIRCLE = { 0.26f, 0.43f, 1.00f };
const Col COLOR_SQUARE = { 1.00f, 0.29f, 0.29f };
const Col COLOR_TRIANGLE = { 1.00f, 0.83f, 0.31f };
const Col COLOR_STAR = { 0.67f, 0.38f, 1.00f };
const Col COLOR_HEXAGON = { 0.25f, 0.78f, 0.35f };
const Col COLOR_BACKGROUND_PANEL = { 0.1f, 0.12f, 0.14f };

int bombsLeft = 10;
int hammersLeft = 10;
ToolType currentTool = TOOL_NONE;

bool isDragging = false;
int dragStartX = -1, dragStartY = -1;

bool isAnimatingInvalidSwap = false;
int invalidX1 = -1, invalidY1 = -1, invalidX2 = -1, invalidY2 = -1;
float invalidSwapTimer = 0.0f;

float cellSize, half, originX, originY;

float iconSize = 0.18f;
float padding = 0.03f;
float uiAreaRight, uiAreaBottom;
float bombCx, bombCy, hammerCx, hammerCy;


float lerp(float a, float b, float t) { return a + (b - a) * t; }
float clampf(float v, float a, float b) { return (v < a) ? a : (v > b) ? b : v; }
float randf() { return rand() / (float)RAND_MAX; }


void drawFilledCircle(float cx, float cy, float radius, int segments = 48) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= segments; ++i) {
        float a = i * 2.0f * M_PI / segments;
        glVertex2f(cx + cosf(a) * radius, cy + sinf(a) * radius);
    }
    glEnd();
}

void drawPolygon(float cx, float cy, int sides, float radius) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    float rotate = (sides % 2 == 0) ? M_PI / sides : -M_PI / 2.0f;
    for (int i = 0; i <= sides; ++i) {
        float a = i * 2.0f * M_PI / sides + rotate;
        glVertex2f(cx + cosf(a) * radius, cy + sinf(a) * radius);
    }
    glEnd();
}

void drawStar(float cx, float cy, int points, float radius) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= points * 2; ++i) {
        float a = i * M_PI / points;
        float r = (i % 2 == 0) ? radius : radius * 0.5f;
        glVertex2f(cx + cosf(a) * r, cy + sinf(a) * r);
    }
    glEnd();
}


void drawSoftShadow(float cx, float cy, float rx, float ry, float centerAlpha) {
    const int seg = 48;
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(0, 0, 0, centerAlpha);
    glVertex2f(cx, cy - ry * 0.12f);
    for (int i = 0; i <= seg; ++i) {
        float a = i * 2.0f * M_PI / seg;
        float vx = cx + cosf(a) * rx;
        float vy = (cy - ry * 0.12f) + sinf(a) * ry;
        glColor4f(0, 0, 0, 0.0f);
        glVertex2f(vx, vy);
    }
    glEnd();
}


void drawSpecularHighlight(float cx, float cy, float sx, float sy, float intensity) {
    glColor4f(1, 1, 1, intensity);
    drawFilledCircle(cx - sx * 0.25f, cy + sy * 0.25f, std::min(sx, sy) * 0.28f, 24);
}

void drawBombIconSmall(float ix, float iy, float size) {
    glEnable(GL_BLEND);
    glColor4f(0.06f, 0.06f, 0.06f, 1.0f);
    drawFilledCircle(ix, iy, size * 0.85f, 24);
    glColor4f(1, 0.9f, 0.4f, 1.0f);
    drawFilledCircle(ix - size * 0.12f, iy + size * 0.28f, size * 0.26f, 14);
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    glVertex2f(ix + size * 0.6f, iy + size * 0.6f);
    glVertex2f(ix + size * 1.05f, iy + size * 1.05f);
    glEnd();
}

void drawHammerIconSmall(float ix, float iy, float size) {
    glEnable(GL_BLEND);
    glColor4f(0.75f, 0.75f, 0.75f, 1.0f);
    glBegin(GL_QUADS);
    glVertex2f(ix - size * 0.85f, iy + size * 0.35f);
    glVertex2f(ix + size * 0.15f, iy + size * 0.35f);
    glVertex2f(ix + size * 0.15f, iy - size * 0.05f);
    glVertex2f(ix - size * 0.85f, iy - size * 0.05f);
    glEnd();
    glColor4f(0.45f, 0.25f, 0.12f, 1.0f);
    glBegin(GL_QUADS);
    glVertex2f(ix - size * 0.2f, iy - size * 0.05f);
    glVertex2f(ix + size * 0.05f, iy - size * 0.05f);
    glVertex2f(ix + size * 0.25f, iy - size * 0.55f);
    glVertex2f(ix - size * 0.05f, iy - size * 0.55f);
    glEnd();
}

void drawDigitStroke(float x, float y, float s, int d) {
    bool seg[7] = {};
    switch (d) {
    case 0: seg[0] = seg[1] = seg[2] = seg[4] = seg[5] = seg[6] = true; break;
    case 1: seg[2] = seg[5] = true; break;
    case 2: seg[0] = seg[2] = seg[3] = seg[4] = seg[6] = true; break;
    case 3: seg[0] = seg[2] = seg[3] = seg[5] = seg[6] = true; break;
    case 4: seg[1] = seg[2] = seg[3] = seg[5] = true; break;
    case 5: seg[0] = seg[1] = seg[3] = seg[5] = seg[6] = true; break;
    case 6: seg[0] = seg[1] = seg[3] = seg[4] = seg[5] = seg[6] = true; break;
    case 7: seg[0] = seg[2] = seg[5] = true; break;
    case 8: for (int i = 0; i < 7; i++) seg[i] = true; break;
    case 9: seg[0] = seg[1] = seg[2] = seg[3] = seg[5] = seg[6] = true; break;
    }
    float w = s * 0.9f, h = s * 1.6f;
    float x0 = x - w * 0.5f, x1 = x + w * 0.5f;
    float y0 = y - h * 0.5f, y1 = y + h * 0.5f;
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    if (seg[0]) { glVertex2f(x0, y1); glVertex2f(x1, y1); }
    if (seg[1]) { glVertex2f(x0, y1); glVertex2f(x0, y); }
    if (seg[2]) { glVertex2f(x1, y1); glVertex2f(x1, y); }
    if (seg[3]) { glVertex2f(x0, y); glVertex2f(x1, y); }
    if (seg[4]) { glVertex2f(x0, y); glVertex2f(x0, y0); }
    if (seg[5]) { glVertex2f(x1, y); glVertex2f(x1, y0); }
    if (seg[6]) { glVertex2f(x0, y0); glVertex2f(x1, y0); }
    glEnd();
}

void drawNumberSmall(float x, float y, float digitSize, int number) {
    std::string s = std::to_string(number);
    int len = (int)s.size();
    float spacing = digitSize * 0.9f;
    for (int i = 0; i < len; ++i) {
        int d = s[len - 1 - i] - '0';
        float px = x - i * spacing;
        drawDigitStroke(px, y, digitSize, d);
    }
}

Col colorForShape(Shape s) {
    switch (s) {
    case CIRCLE: return COLOR_CIRCLE;
    case SQUARE: return COLOR_SQUARE;
    case TRIANGLE: return COLOR_TRIANGLE;
    case STAR: return COLOR_STAR;
    case HEXAGON: return COLOR_HEXAGON;
    default: return { 0.5f,0.5f,0.5f };
    }
}

Shape randomShape() { return static_cast<Shape>(rand() % 5); }


bool ndcToCellIndex(double mx, double my, int& outX, int& outY, float originX, float originY, float cellSize) {
    float fx = (float)((mx - originX) / cellSize);
    float fy = (float)((my - originY) / cellSize);
    int ix = (int)floorf(fx);
    int iy = (int)floorf(fy);
    if (ix >= 0 && ix < BOARD_SIZE && iy >= 0 && iy < BOARD_SIZE) {
        outX = ix; outY = iy; return true;
    }
    return false;
}


void spawnParticlesAt(float cx, float cy, float cellSize, const Col& color) {
    for (int i = 0; i < PARTICLES_PER_BREAK; ++i) {
        Particle p;
        p.x = cx + (randf() - 0.5f) * cellSize * 0.3f;
        p.y = cy + (randf() - 0.5f) * cellSize * 0.3f;
        float ang = randf() * 2.0f * (float)M_PI;
        float sp = 0.2f + randf() * 0.6f;
        p.vx = cosf(ang) * sp * 0.25f;
        p.vy = sinf(ang) * sp * 0.25f + 0.02f;
        p.maxLife = 0.35f + randf() * 0.45f;
        p.life = p.maxLife;
        p.size = 0.007f + randf() * 0.012f;
        particles.push_back(p);
    }
}

void drawParticles() {
    glEnable(GL_BLEND);
    for (auto& p : particles) {
        float a = clampf(p.life / p.maxLife, 0.0f, 1.0f);
        glColor4f(1, 1, 1, a);
        drawFilledCircle(p.x, p.y, p.size, 12);
    }
}

bool checkMatchAt(Shape tempBoard[BOARD_SIZE][BOARD_SIZE], int x, int y) {
    if (tempBoard[x][y] == NONE) return false;
    int hRun = 1;
    for (int k = x - 1; k >= 0 && tempBoard[k][y] == tempBoard[x][y]; k--) hRun++;
    for (int k = x + 1; k < BOARD_SIZE && tempBoard[k][y] == tempBoard[x][y]; k++) hRun++;
    if (hRun >= 3) return true;
    int vRun = 1;
    for (int k = y - 1; k >= 0 && tempBoard[x][k] == tempBoard[x][y]; k--) vRun++;
    for (int k = y + 1; k < BOARD_SIZE && tempBoard[x][k] == tempBoard[x][y]; k++) vRun++;
    if (vRun >= 3) return true;
    return false;
}

bool isValidSwap(int x1, int y1, int x2, int y2) {
  
    if (x1 < 0 || x1 >= BOARD_SIZE || y1 < 0 || y1 >= BOARD_SIZE) return false;
    if (x2 < 0 || x2 >= BOARD_SIZE || y2 < 0 || y2 >= BOARD_SIZE) return false;
   
    if (board[x1][y1].shape == NONE || board[x2][y2].shape == NONE) return false;
    
    if (abs(x1 - x2) + abs(y1 - y2) != 1) return false;

    Shape tempBoard[BOARD_SIZE][BOARD_SIZE];
    for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) tempBoard[x][y] = board[x][y].shape;
    std::swap(tempBoard[x1][y1], tempBoard[x2][y2]);
    return checkMatchAt(tempBoard, x1, y1) || checkMatchAt(tempBoard, x2, y2);
}

void startInvalidSwap(int x1, int y1, int x2, int y2) {
    isAnimatingInvalidSwap = true;
    invalidX1 = x1; invalidY1 = y1;
    invalidX2 = x2; invalidY2 = y2;
    invalidSwapTimer = 0.0f;

    board[x1][y1].isMoving = true;
    board[x2][y2].isMoving = true;
}


bool findAndMarkMatches() {
    bool any = false;
    for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) board[x][y].matched = false;

    // horizontal
    for (int y = 0; y < BOARD_SIZE; y++) {
        int runStart = 0;
        for (int x = 1; x <= BOARD_SIZE; x++) {
            bool same = (x < BOARD_SIZE && board[x][y].shape != NONE && board[x][y].shape == board[x - 1][y].shape);
            if (!same) {
                int runLen = x - runStart;
                if (runLen >= 3) {
                    any = true;
                    for (int k = runStart; k < x; k++) board[k][y].matched = true;
                    if (runLen == 4) board[runStart + 1][y].bomb = BOMB_ROW;
                    if (runLen >= 5) board[runStart + runLen / 2][y].bomb = BOMB_COLOR;
                }
                runStart = x;
            }
        }
    }


    for (int x = 0; x < BOARD_SIZE; x++) {
        int runStart = 0;
        for (int y = 1; y <= BOARD_SIZE; y++) {
            bool same = (y < BOARD_SIZE && board[x][y].shape != NONE && board[x][y].shape == board[x][y - 1].shape);
            if (!same) {
                int runLen = y - runStart;
                if (runLen >= 3) {
                    any = true;
                    for (int k = runStart; k < y; k++) board[x][k].matched = true;
                    if (runLen == 4) board[x][runStart + 1].bomb = BOMB_COL;
                    if (runLen >= 5) board[x][runStart + runLen / 2].bomb = BOMB_COLOR;
                }
                runStart = y;
            }
        }
    }

    bool expanded;
    do {
        expanded = false;
        for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) {
            if (board[x][y].matched && board[x][y].bomb != BOMB_NONE) {
                BombType b = board[x][y].bomb;
                if (b == BOMB_ROW) {
                    for (int cx = 0; cx < BOARD_SIZE; ++cx) if (!board[cx][y].matched) { board[cx][y].matched = true; expanded = true; }
                }
                else if (b == BOMB_COL) {
                    for (int cy = 0; cy < BOARD_SIZE; ++cy) if (!board[x][cy].matched) { board[x][cy].matched = true; expanded = true; }
                }
                else if (b == BOMB_COLOR) {
                    Shape target = board[x][y].shape;
                    if (target != NONE) {
                        for (int cx = 0; cx < BOARD_SIZE; ++cx) for (int cy = 0; cy < BOARD_SIZE; ++cy)
                            if (!board[cx][cy].matched && board[cx][cy].shape == target) { board[cx][cy].matched = true; expanded = true; }
                    }
                }
                board[x][y].bomb = BOMB_NONE;
            }
        }
    } while (expanded);

    if (any) {
        for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) {
            if (board[x][y].matched) {
                board[x][y].dying = true;
                board[x][y].deathTimer = 0.0f;
                board[x][y].scale = 1.0f;
            }
        }
    }
    return any;
}

void collapseAndRefill() {
    for (int x = 0; x < BOARD_SIZE; x++) {
        std::vector<Cell> kept;
        for (int y = 0; y < BOARD_SIZE; y++) {
            if (board[x][y].shape != NONE && !board[x][y].dying) {
                kept.push_back(board[x][y]);
            }
        }
        int y = 0;
        for (; y < (int)kept.size(); ++y) {
            board[x][y] = kept[y];
            board[x][y].selected = false;
            board[x][y].matched = false;
            board[x][y].targetHover = false;
            board[x][y].hover = 0.0f;
            board[x][y].vanish = 0.0f;
            board[x][y].dying = false;
            board[x][y].deathTimer = 0.0f;
            board[x][y].offsetX = 0.0f;
            board[x][y].offsetY = 0.0f;
            board[x][y].isMoving = false;
            board[x][y].moveTimer = 0.0f;
        }
        for (; y < BOARD_SIZE; ++y) {
            Shape s = randomShape();
            board[x][y].shape = s;
            board[x][y].color = colorForShape(s);
            board[x][y].hover = 0.0f;
            board[x][y].targetHover = false;
            board[x][y].selected = false;
            board[x][y].matched = false;
            board[x][y].vanish = 0.0f;
            board[x][y].dying = false;
            board[x][y].deathTimer = 0.0f;
            board[x][y].bomb = BOMB_NONE;
            board[x][y].scale = 1.0f;
            board[x][y].offsetX = 0.0f;
            board[x][y].offsetY = 0.0f;
            board[x][y].isMoving = false;
            board[x][y].moveTimer = 0.0f;
        }
    }
}


bool areAdjacent(int x1, int y1, int x2, int y2) {
    int dx = abs(x1 - x2), dy = abs(y1 - y2);
    return (dx + dy) == 1;
}


void beginSwap(int x1, int y1, int x2, int y2) {
    board[x1][y1].isMoving = true;
    board[x1][y1].moveTimer = 0.0f;
    board[x1][y1].offsetX = (x2 - x1) * cellSize;
    board[x1][y1].offsetY = (y2 - y1) * cellSize;

    board[x2][y2].isMoving = true;
    board[x2][y2].moveTimer = 0.0f;
    board[x2][y2].offsetX = (x1 - x2) * cellSize;
    board[x2][y2].offsetY = (y1 - y2) * cellSize;
}

void finalizeSwap(int x1, int y1, int x2, int y2) {
    std::swap(board[x1][y1].shape, board[x2][y2].shape);
    std::swap(board[x1][y1].color, board[x2][y2].color);
    std::swap(board[x1][y1].bomb, board[x2][y2].bomb);
    board[x1][y1].isMoving = board[x2][y2].isMoving = false;
    board[x1][y1].offsetX = board[x1][y1].offsetY = 0.0f;
    board[x2][y2].offsetX = board[x2][y2].offsetY = 0.0f;
    board[x1][y1].matched = board[x2][y2].matched = false;
    board[x1][y1].dying = board[x2][y2].dying = false;
    board[x1][y1].scale = board[x2][y2].scale = 1.0f;
}
void drawFilledCircle(float cx, float cy, float radius, int segments = 48) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= segments; ++i) {
        float a = i * 2.0f * M_PI / segments;
        glVertex2f(cx + cosf(a) * radius, cy + sinf(a) * radius);
    }
    glEnd();
}
void drawCellVisual(const Cell& c, float cx, float cy, float cellSize) {
    if (c.shape == NONE && !c.dying) return;
    float sscale = c.scale;
    const float baseFactor = 0.36f;
    const float hoverMaxScale = 1.12f;
    float scaleHover = 1.0f + (hoverMaxScale - 1.0f) * c.hover;
    float scale = sscale * scaleHover;
    float size = cellSize * baseFactor * scale;
    size = std::min(size, cellSize * 0.49f);
    float visibleAlpha = 1.0f - c.vanish;
    if (c.dying) {
        float t = clampf(c.deathTimer / BREAK_DURATION, 0.0f, 1.0f);
        visibleAlpha = 1.0f - t;
    }
    if (visibleAlpha <= 0.001f) return;

    float drawX = cx + c.offsetX;
    float drawY = cy + c.offsetY;


    glEnable(GL_BLEND);
    float shadowOffsetX = cellSize * 0.04f * scale; 
    float shadowOffsetY = cellSize * -0.04f * scale;
    float shadowSize = size * 1.1f;
    float shadowAlpha = 0.22f + 0.12f * c.hover;


    drawSoftShadow(drawX + shadowOffsetX, drawY + shadowOffsetY, shadowSize * 1.0f, shadowSize * 0.5f, shadowAlpha);
   

    float lr = std::min(c.color.r + 0.18f, 1.0f);
    float lg = std::min(c.color.g + 0.18f, 1.0f);
    float lb = std::min(c.color.b + 0.18f, 1.0f);
    glColor4f(lr, lg, lb, visibleAlpha);

    switch (c.shape) {
    case CIRCLE: drawFilledCircle(drawX, drawY, size * 0.62f); break;
    case SQUARE: drawPolygon(drawX, drawY, 4, size * 0.62f); break;
    case TRIANGLE: drawPolygon(drawX, drawY, 3, size * 0.62f); break;
    case STAR: drawStar(drawX, drawY, 5, size * 0.60f); break;
    case HEXAGON: drawPolygon(drawX, drawY, 6, size * 0.62f); break;
    }

    glColor4f(c.color.r, c.color.g, c.color.b, visibleAlpha);
    switch (c.shape) {
    case CIRCLE: drawFilledCircle(drawX, drawY, size); break;
    case SQUARE: drawPolygon(drawX, drawY, 4, size); break;
    case TRIANGLE: drawPolygon(drawX, drawY, 3, size); break;
    case STAR: drawStar(drawX, drawY, 5, size); break;
    case HEXAGON: drawPolygon(drawX, drawY, 6, size); break;
    }

    drawSpecularHighlight(drawX, drawY, size, size, 0.12f + 0.18f * c.hover);


    if (c.selected) {
        float haloAlpha = 0.22f, haloScale = 1.10f;
        glColor4f(c.color.r, c.color.g, c.color.b, haloAlpha);
        switch (c.shape) {
        case CIRCLE: drawFilledCircle(drawX, drawY, size * haloScale * 1.06f); break;
        case SQUARE: drawPolygon(drawX, drawY, 4, size * haloScale * 1.06f); break;
        case TRIANGLE: drawPolygon(drawX, drawY, 3, size * haloScale * 1.06f); break;
        case STAR: drawStar(drawX, drawY, 5, size * haloScale * 1.06f); break;
        case HEXAGON: drawPolygon(drawX, drawY, 6, size * haloScale * 1.06f); break;
        }
    }

   
    if (c.hover > 0.01f) {
        float edgeAlpha = 0.06f * c.hover;
        glLineWidth(1.2f);
        glColor4f(1, 1, 1, edgeAlpha);
        const int seg = 36;
        glBegin(GL_LINE_LOOP);
        for (int i = 0; i < seg; i++) {
            float a = i * 2.0f * M_PI / seg;
            glVertex2f(drawX + cosf(a) * size * 1.02f, drawY + sinf(a) * size * 1.02f);
        }
        glEnd();
    }

 
    if (c.bomb != BOMB_NONE) {
        glColor4f(1, 1, 1, 0.9f);
        drawStar(drawX + cellSize * 0.22f, drawY + cellSize * 0.22f, 5, cellSize * 0.08f);
    }
}


void initBoardRandom() {
    for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) {
        Shape s = randomShape();
        board[x][y].shape = s;
        board[x][y].color = colorForShape(s);
        board[x][y].hover = 0.0f; board[x][y].targetHover = false;
        board[x][y].selected = false; board[x][y].matched = false;
        board[x][y].vanish = 0.0f; board[x][y].dying = false; board[x][y].deathTimer = 0.0f;
        board[x][y].bomb = BOMB_NONE; board[x][y].scale = 1.0f;
        board[x][y].offsetX = 0.0f; board[x][y].offsetY = 0.0f; board[x][y].isMoving = false;
    }
    for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) {
        while ((x >= 2 && board[x][y].shape == board[x - 1][y].shape && board[x - 2][y].shape == board[x - 1][y].shape) ||
            (y >= 2 && board[x][y].shape == board[x][y - 1].shape && board[x][y - 2].shape == board[x][y - 1].shape)) {
            board[x][y].shape = randomShape();
            board[x][y].color = colorForShape(board[x][y].shape);
        }
    }
}

void initializeUIMetrics() {
    cellSize = BOARD_VIS_SIZE / float(BOARD_SIZE);
    half = BOARD_VIS_SIZE * 0.5f;
    originX = -half;
    originY = -half;

    uiAreaRight = 0.95f;
    uiAreaBottom = -0.95f;
    bombCx = uiAreaRight - iconSize * 0.5f;
    bombCy = uiAreaBottom + iconSize * 0.5f + iconSize + padding * 0.5f;
    hammerCx = uiAreaRight - iconSize * 0.5f;
    hammerCy = uiAreaBottom + iconSize * 0.5f;
}

void applyBombAt(int cx, int cy) {
    for (int dx = -1; dx <= 1; ++dx) for (int dy = -1; dy <= 1; ++dy) {
        int x = cx + dx, y = cy + dy;
        if (x >= 0 && x < BOARD_SIZE && y >= 0 && y < BOARD_SIZE && board[x][y].shape != NONE && !board[x][y].dying) {
            board[x][y].dying = true;
            board[x][y].deathTimer = 0.0f;
        }
    }
}

void applyHammerAt(int cx, int cy) {
    if (cx >= 0 && cx < BOARD_SIZE && cy >= 0 && cy < BOARD_SIZE && board[cx][cy].shape != NONE && !board[cx][cy].dying) {
        board[cx][cy].dying = true;
        board[cx][cy].deathTimer = 0.0f;
    }
}


int main() {
    srand((unsigned int)time(nullptr));
    if (!glfwInit()) { std::cerr << "GLFW init failed\n"; return -1; }
    GLFWwindow* win = glfwCreateWindow(WINDOW_SIZE, WINDOW_SIZE, "Three in a Row - Fixed", NULL, NULL);
    if (!win) { glfwTerminate(); return 0; }
    glfwMakeContextCurrent(win);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    initializeUIMetrics();
    initBoardRandom();
    bombsLeft = 5; hammersLeft = 5; currentTool = TOOL_NONE;
    bool hasSelection = false; int selX = -1, selY = -1;
    double lastTime = glfwGetTime();
    static bool prevMouseDown = false;
    static double prevMx = 0.0, prevMy = 0.0;
    static bool swapInProgress = false;
    static bool swapCommit = false;
    static int swapX1 = -1, swapY1 = -1, swapX2 = -1, swapY2 = -1;


    while (!glfwWindowShouldClose(win)) {
        double now = glfwGetTime();
        float dt = (float)(now - lastTime);
        if (dt > 0.05f) dt = 0.05f;
        lastTime = now;

        int fbW, fbH; glfwGetFramebufferSize(win, &fbW, &fbH);
        glViewport(0, 0, fbW, fbH);
        glClear(GL_COLOR_BUFFER_BIT);
        glLoadIdentity();


        glColor3f(0x9E / 255.0f, 0xBA / 255.0f, 0xD9 / 255.0f);
        glBegin(GL_QUADS);
        glVertex2f(-1.0f, -1.0f); glVertex2f(1.0f, -1.0f);
        glVertex2f(1.0f, 1.0f); glVertex2f(-1.0f, 1.0f);
        glEnd();


        const float shadowRadius = half * 1.05f;
        const float shadowBlur = 0.08f;

        glEnable(GL_BLEND);
        glBegin(GL_TRIANGLE_FAN);
        
        glColor4f(0.0f, 0.0f, 0.0f, 0.0f);
        glVertex2f(0.0f, 0.0f);

        const int seg = 64;
        glColor4f(0.0f, 0.0f, 0.0f, 0.25f);
        for (int i = 0; i <= seg; ++i) {
            float a = i * 2.0f * M_PI / seg;
            glVertex2f(cosf(a) * shadowRadius, sinf(a) * shadowRadius);
        }
        glEnd();

        glBegin(GL_TRIANGLE_STRIP);
        for (int i = 0; i <= seg; ++i) {
            float a = i * 2.0f * M_PI / seg;
           
            glColor4f(0.0f, 0.0f, 0.0f, 0.25f);
            glVertex2f(cosf(a) * shadowRadius, sinf(a) * shadowRadius);

            glColor4f(0.0f, 0.0f, 0.0f, 0.0f);
            glVertex2f(cosf(a) * (shadowRadius + shadowBlur), sinf(a) * (shadowRadius + shadowBlur));
        }
        glEnd();
       

        glColor3f(COLOR_BACKGROUND_PANEL.r * 1.5f, COLOR_BACKGROUND_PANEL.g * 1.5f, COLOR_BACKGROUND_PANEL.b * 1.5f);
        glBegin(GL_QUADS);
        glVertex2f(-half, -half); glVertex2f(half, -half);
        glVertex2f(half, half); glVertex2f(-half, half);
        glEnd();

      
        glLineWidth(1.0f); glColor4f(1, 1, 1, 0.08f);
        glBegin(GL_LINES);
        for (int i = 0; i <= BOARD_SIZE; i++) {
            float gx = originX + i * cellSize;
            glVertex2f(gx, originY); glVertex2f(gx, originY + BOARD_VIS_SIZE);
        }
        for (int j = 0; j <= BOARD_SIZE; j++) {
            float gy = originY + j * cellSize;
            glVertex2f(originX, gy); glVertex2f(originX + BOARD_VIS_SIZE, gy);
        }
        glEnd();


        double mxp, myp; glfwGetCursorPos(win, &mxp, &myp);
        double mx = (mxp / fbW) * 2.0 - 1.0;
        double my = 1.0 - (myp / fbH) * 2.0;
        int hx = -1, hy = -1;
        ndcToCellIndex(mx, my, hx, hy, originX, originY, cellSize);

      
        for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) {
            board[x][y].targetHover = (x == hx && y == hy);
        }

     
        float bx0 = bombCx - iconSize * 0.5f, bx1 = bombCx + iconSize * 0.5f;
        float by0 = bombCy - iconSize * 0.5f, by1 = bombCy + iconSize * 0.5f;
        float hx0 = hammerCx - iconSize * 0.5f, hx1 = hammerCx + iconSize * 0.5f;
        float hy0 = hammerCy - iconSize * 0.5f, hy1 = hammerCy + iconSize * 0.5f;
        bool mouseDown = (glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS);

        if (!swapInProgress) {
            if (mouseDown && !prevMouseDown) {
                if (mx >= bx0 && mx <= bx1 && my >= by0 && my <= by1) {
                    if (bombsLeft > 0) currentTool = (currentTool == TOOL_BOMB ? TOOL_NONE : TOOL_BOMB);
                    hasSelection = false; if (selX != -1) board[selX][selY].selected = false; selX = selY = -1;
                }
                else if (mx >= hx0 && mx <= hx1 && my >= hy0 && my <= hy1) {
                    if (hammersLeft > 0) currentTool = (currentTool == TOOL_HAMMER ? TOOL_NONE : TOOL_HAMMER);
                    hasSelection = false; if (selX != -1) board[selX][selY].selected = false; selX = selY = -1;
                }
                else {
                    int cx, cy;
                    if (ndcToCellIndex(mx, my, cx, cy, originX, originY, cellSize)) {
                        if (currentTool != TOOL_NONE) {
                            if (currentTool == TOOL_BOMB && bombsLeft > 0) {
                                applyBombAt(cx, cy); bombsLeft--; currentTool = TOOL_NONE;
                            }
                            else if (currentTool == TOOL_HAMMER && hammersLeft > 0) {
                                applyHammerAt(cx, cy); hammersLeft--; currentTool = TOOL_NONE;
                            }
                        }
                        else if (!board[cx][cy].dying && board[cx][cy].shape != NONE) {
                            isDragging = true; dragStartX = cx; dragStartY = cy;
                            hasSelection = true; selX = cx; selY = cy; board[selX][selY].selected = true;
                        }
                    }
                    else {
                        if (hasSelection) { board[selX][selY].selected = false; hasSelection = false; selX = selY = -1; }
                        currentTool = TOOL_NONE;
                    }
                }
            }
            else if (mouseDown && prevMouseDown && isDragging) {
                int cx, cy;
                if (ndcToCellIndex(mx, my, cx, cy, originX, originY, cellSize)) {
                    if ((cx != dragStartX || cy != dragStartY) && areAdjacent(dragStartX, dragStartY, cx, cy)) {
                       
                        if (isValidSwap(dragStartX, dragStartY, cx, cy)) {
                           
                            swapX1 = dragStartX; swapY1 = dragStartY;
                            swapX2 = cx; swapY2 = cy;
                            swapCommit = true;                
                            beginSwap(swapX1, swapY1, swapX2, swapY2);

                            swapInProgress = true;

                          
                            isDragging = false; dragStartX = dragStartY = -1;
                            if (selX != -1) board[selX][selY].selected = false;
                            hasSelection = false; selX = selY = -1;
                        }
                        else {
                           
                            startInvalidSwap(dragStartX, dragStartY, cx, cy);

                            
                            isDragging = false; dragStartX = dragStartY = -1;
                            if (selX != -1) board[selX][selY].selected = false;
                            hasSelection = false; selX = selY = -1;
                        }
                    }
                }
            }

            else if (!mouseDown && prevMouseDown) {
                if (isDragging) {

                    board[selX][selY].selected = false; hasSelection = false; selX = selY = -1;
                }
                isDragging = false; dragStartX = dragStartY = -1;
            }
        }

        
        for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) {
            Cell& c = board[x][y];
            float target = c.targetHover ? 1.0f : 0.0f;
            float t = 1.0f - expf(-HOVER_SPEED * dt);
            c.hover = lerp(c.hover, target, t);

            if (c.dying) {
                c.deathTimer += dt;
                float p = clampf(c.deathTimer / BREAK_DURATION, 0.0f, 1.0f);
                c.scale = 1.0f - p;
                c.vanish = p;
                if (c.deathTimer >= BREAK_DURATION) {
                    float px = originX + (x + 0.5f) * cellSize;
                    float py = originY + (y + 0.5f) * cellSize;
                    spawnParticlesAt(px, py, cellSize, c.color);
                    c.shape = NONE; c.vanish = 1.0f; c.matched = false;
                    c.dying = false;
                }
            }
            else if (c.isMoving) {
                c.moveTimer += dt;
                float p = clampf(c.moveTimer / SWAP_DURATION, 0.0f, 1.0f);
                float moveT = 1.0f - cosf(p * M_PI * 0.5f);
                float targetX = (swapX1 == x && swapY1 == y) ? (swapX2 - swapX1) * cellSize : (swapX1 - swapX2) * cellSize;
                float targetY = (swapX1 == x && swapY1 == y) ? (swapY2 - swapY1) * cellSize : (swapY1 - swapY2) * cellSize;
                c.offsetX = targetX * (1.0f - moveT);
                c.offsetY = targetY * (1.0f - moveT);
                if (c.moveTimer >= SWAP_DURATION) {
                    c.isMoving = false;
                    c.offsetX = c.offsetY = 0.0f;
                }
            }
        }

        if (swapInProgress) {
            
            if (swapX1 >= 0 && swapX2 >= 0) {
                bool allStopped = !board[swapX1][swapY1].isMoving && !board[swapX2][swapY2].isMoving;
                if (allStopped) {
                    
                    if (swapCommit) {
                        finalizeSwap(swapX1, swapY1, swapX2, swapY2);
                    }
                    swapCommit = false;
                    swapInProgress = false;
                    swapX1 = swapY1 = swapX2 = swapY2 = -1;
                }
            }
            else {
                
                swapCommit = false;
                swapInProgress = false;
                swapX1 = swapY1 = swapX2 = swapY2 = -1;
            }
        }

        if (isAnimatingInvalidSwap) {
            invalidSwapTimer += dt;
            float t = invalidSwapTimer / SWAP_DURATION; 


            int dx = invalidX2 - invalidX1;
            int dy = invalidY2 - invalidY1;

            if (t < 0.5f) {
                
                float f = t * 2.0f; 
                board[invalidX1][invalidY1].offsetX = dx * f * cellSize;
                board[invalidX1][invalidY1].offsetY = dy * f * cellSize;
                board[invalidX2][invalidY2].offsetX = -dx * f * cellSize;
                board[invalidX2][invalidY2].offsetY = -dy * f * cellSize;
            }
            else if (t < 1.0f) {
                
                float f = 1.0f - (t - 0.5f) * 2.0f; // 1..0
                board[invalidX1][invalidY1].offsetX = dx * f * cellSize;
                board[invalidX1][invalidY1].offsetY = dy * f * cellSize;
                board[invalidX2][invalidY2].offsetX = -dx * f * cellSize;
                board[invalidX2][invalidY2].offsetY = -dy * f * cellSize;
            }
            else {
                
                board[invalidX1][invalidY1].offsetX = 0.0f;
                board[invalidX1][invalidY1].offsetY = 0.0f;
                board[invalidX2][invalidY2].offsetX = 0.0f;
                board[invalidX2][invalidY2].offsetY = 0.0f;
                board[invalidX1][invalidY1].isMoving = false;
                board[invalidX2][invalidY2].isMoving = false;
                isAnimatingInvalidSwap = false;
                invalidX1 = invalidY1 = invalidX2 = invalidY2 = -1;
                invalidSwapTimer = 0.0f;
            }
        }


      
        for (auto it = particles.begin(); it != particles.end();) {
            it->life -= dt;
            it->x += it->vx * dt; it->y += it->vy * dt;
            it->vy -= 0.6f * dt;
            if (it->life <= 0.0f) it = particles.erase(it); else ++it;
        }

        
        bool loopAgain = true;
        while (loopAgain) {
            loopAgain = false;
            if (findAndMarkMatches()) {
                for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) {
                    if (board[x][y].matched) {
                        float px = originX + (x + 0.5f) * cellSize;
                        float py = originY + (y + 0.5f) * cellSize;
                        spawnParticlesAt(px, py, cellSize, board[x][y].color);
                        board[x][y].shape = NONE;
                        board[x][y].matched = false;
                        board[x][y].dying = false;
                        board[x][y].vanish = 1.0f;
                        board[x][y].bomb = BOMB_NONE;
                    }
                }
                collapseAndRefill();
                loopAgain = true;
            }
            bool anyNone = false;
            for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) if (board[x][y].shape == NONE) anyNone = true;
            if (anyNone) {
                collapseAndRefill();
                loopAgain = true;
            }
        }

        
        for (int y = 0; y < BOARD_SIZE; y++) for (int x = 0; x < BOARD_SIZE; x++) {
            float cx = originX + (x + 0.5f) * cellSize;
            float cy = originY + (y + 0.5f) * cellSize;
            drawCellVisual(board[x][y], cx, cy, cellSize);
        }
        drawParticles();


       
        glEnable(GL_BLEND);
        float ibx0 = bombCx - iconSize * 0.5f, ibx1 = bombCx + iconSize * 0.5f;
        float iby0 = bombCy - iconSize * 0.5f, iby1 = bombCy + iconSize * 0.5f;
        float ihx0 = hammerCx - iconSize * 0.5f, ihx1 = hammerCx + iconSize * 0.5f;
        float ihy0 = hammerCy - iconSize * 0.5f, ihy1 = hammerCy + iconSize * 0.5f;


        if (currentTool == TOOL_BOMB) { glColor4f(1, 1, 1, 0.18f); glBegin(GL_QUADS); glVertex2f(ibx0, iby0); glVertex2f(ibx1, iby0); glVertex2f(ibx1, iby1); glVertex2f(ibx0, iby1); glEnd(); }
        if (currentTool == TOOL_HAMMER) { glColor4f(1, 1, 1, 0.18f); glBegin(GL_QUADS); glVertex2f(ihx0, ihy0); glVertex2f(ihx1, ihy0); glVertex2f(ihx1, ihy1); glVertex2f(ihx0, ihy1); glEnd(); }

        glColor4f(COLOR_BACKGROUND_PANEL.r, COLOR_BACKGROUND_PANEL.g, COLOR_BACKGROUND_PANEL.b, 0.9f);
        glBegin(GL_QUADS);
        glVertex2f(ibx0, iby0); glVertex2f(ibx1, iby0); glVertex2f(ibx1, iby1); glVertex2f(ibx0, iby1);
        glVertex2f(ihx0, ihy0); glVertex2f(ihx1, ihy0); glVertex2f(ihx1, ihy1); glVertex2f(ihx0, ihy1);
        glEnd();

        drawBombIconSmall(bombCx, bombCy, iconSize * 0.34f);
        drawHammerIconSmall(hammerCx, hammerCy, iconSize * 0.34f);

        float numOffset = iconSize * 0.28f;
        glColor4f(1, 1, 1, 1);
        drawNumberSmall(ibx1 - numOffset * 0.2f, iby0 + numOffset * 0.2f, iconSize * 0.08f, bombsLeft);
        drawNumberSmall(ihx1 - numOffset * 0.2f, ihy0 + numOffset * 0.2f, iconSize * 0.08f, hammersLeft);

        prevMouseDown = mouseDown;
        prevMx = mx; prevMy = my;
        glfwSwapBuffers(win);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
