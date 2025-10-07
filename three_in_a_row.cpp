#include <GLFW/glfw3.h>
#include <cmath>
#include <vector>
#include <cstdlib>
#include <ctime>
#include <algorithm>
#include <iostream>
#include <tuple>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

const int BOARD_SIZE = 7;
const int WINDOW_SIZE = 800;
const float BOARD_VIS_SIZE = 1.6f;
const float HOVER_SPEED = 8.0f; 
const float FADE_SPEED = 6.0f; 
const float SWAP_ANIM_TIME = 0.12f;

enum Shape { NONE = -1, CIRCLE = 0, SQUARE = 1, TRIANGLE = 2, STAR = 3, HEXAGON = 4 };

struct Col { float r, g, b; };

struct Cell {
    Shape shape = NONE;
    Col color = { 0,0,0 };
    float hover = 0.0f;
    bool targetHover = false;
    bool selected = false;
    bool matched = false;
    float vanish = 0.0f;
};

static Cell board[BOARD_SIZE][BOARD_SIZE];

const Col COLOR_CIRCLE = { 0.26f, 0.43f, 1.00f };
const Col COLOR_SQUARE = { 1.00f, 0.29f, 0.29f }; 
const Col COLOR_TRIANGLE = { 1.00f, 0.83f, 0.31f };
const Col COLOR_STAR = { 0.67f, 0.38f, 1.00f };
const Col COLOR_HEXAGON = { 0.25f, 0.78f, 0.35f };

float lerp(float a, float b, float t) { return a + (b - a) * t; }
float clampf(float v, float a, float b) { return (v < a) ? a : (v > b) ? b : v; }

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

void drawCellVisual(const Cell& c, float cx, float cy, float cellSize) {
    if (c.shape == NONE) return;
    glDisable(GL_CULL_FACE);


    const float baseFactor = 0.36f;
    const float hoverMaxScale = 1.12f;
    float scale = 1.0f + (hoverMaxScale - 1.0f) * c.hover;
    float size = cellSize * baseFactor * scale;
    size = std::min(size, cellSize * 0.49f);

    float visibleAlpha = 1.0f - c.vanish;
    if (visibleAlpha <= 0.001f) return;

    float rx = size * 1.15f;
    float ry = size * 0.58f;
    glEnable(GL_BLEND);
    drawSoftShadow(cx, cy, rx, ry, 0.22f + 0.12f * c.hover);

    float lr = std::min(c.color.r + 0.18f, 1.0f);
    float lg = std::min(c.color.g + 0.18f, 1.0f);
    float lb = std::min(c.color.b + 0.18f, 1.0f);

    glColor4f(lr, lg, lb, visibleAlpha);
    switch (c.shape) {
    case CIRCLE: drawFilledCircle(cx, cy, size * 0.62f); break;
    case SQUARE: drawPolygon(cx, cy, 4, size * 0.62f); break;
    case TRIANGLE: drawPolygon(cx, cy, 3, size * 0.62f); break;
    case STAR: drawStar(cx, cy, 5, size * 0.60f); break;
    case HEXAGON: drawPolygon(cx, cy, 6, size * 0.62f); break;
    default: break;
    }

    glColor4f(c.color.r, c.color.g, c.color.b, visibleAlpha);
    switch (c.shape) {
    case CIRCLE: drawFilledCircle(cx, cy, size); break;
    case SQUARE: drawPolygon(cx, cy, 4, size); break;
    case TRIANGLE: drawPolygon(cx, cy, 3, size); break;
    case STAR: drawStar(cx, cy, 5, size); break;
    case HEXAGON: drawPolygon(cx, cy, 6, size); break;
    default: break;
    }

    drawSpecularHighlight(cx, cy, size, size, 0.12f + 0.18f * c.hover);

    if (c.selected) {
        float haloAlpha = 0.22f; 
        float haloScale = 1.10f; 
        glEnable(GL_BLEND);
        glColor4f(c.color.r, c.color.g, c.color.b, haloAlpha);

        switch (c.shape) {
        case CIRCLE:
            drawFilledCircle(cx, cy, size * haloScale * 1.06f);
            break;
        case SQUARE:
            drawPolygon(cx, cy, 4, size * haloScale * 1.06f);
            break;
        case TRIANGLE:
            drawPolygon(cx, cy, 3, size * haloScale * 1.06f);
            break;
        case STAR:
            drawStar(cx, cy, 5, size * haloScale * 1.06f);
            break;
        case HEXAGON:
            drawPolygon(cx, cy, 6, size * haloScale * 1.06f);
            break;
        default:
            break;
        }

        float rimAlpha = 0.06f;
        glColor4f(1.0f, 1.0f, 1.0f, rimAlpha);
        glLineWidth(1.0f);
        if (c.shape == CIRCLE) {
            const int seg = 48;
            glBegin(GL_LINE_LOOP);
            for (int i = 0; i < seg; ++i) {
                float a = i * 2.0f * M_PI / seg;
                glVertex2f(cx + cosf(a) * size * 1.08f, cy + sinf(a) * size * 1.08f);
            }
            glEnd();
        }
        else {
            int sides = (c.shape == STAR ? 10 : (c.shape == HEXAGON ? 6 : (c.shape == TRIANGLE ? 3 : 4)));
            glBegin(GL_LINE_LOOP);
            for (int i = 0; i < sides; i++) {
                float a = i * 2.0f * M_PI / sides;
                float r = size * 1.08f * (c.shape == STAR ? ((i % 2 == 0) ? 1.0f : 0.5f) : 1.0f);
                glVertex2f(cx + cosf(a) * r, cy + sinf(a) * r);
            }
            glEnd();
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
            glVertex2f(cx + cosf(a) * size * 1.02f, cy + sinf(a) * size * 1.02f);
        }
        glEnd();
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

Shape randomShape() {
    return static_cast<Shape>(rand() % 5);
}

bool ndcToCellIndex(double mx, double my, int& outX, int& outY, float originX, float originY, float cellSize) {
    float fx = (float)((mx - originX) / cellSize);
    float fy = (float)((my - originY) / cellSize);
    int ix = (int)floorf(fx);
    int iy = (int)floorf(fy);
    if (ix >= 0 && ix < BOARD_SIZE && iy >= 0 && iy < BOARD_SIZE) {
        outX = ix; outY = iy;
        return true;
    }
    return false;
}

bool findAndMarkMatches() {
    bool any = false;
    for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) board[x][y].matched = false;

    for (int y = 0; y < BOARD_SIZE; y++) {
        int runStart = 0;
        for (int x = 1; x <= BOARD_SIZE; x++) {
            bool same = false;
            if (x < BOARD_SIZE && board[x][y].shape != NONE && board[x][y].shape == board[x - 1][y].shape && board[x][y].vanish < 0.999f && board[x - 1][y].vanish < 0.999f) same = true;
            if (!same) {
                int runLen = x - runStart;
                if (runLen >= 3) {
                    any = true;
                    for (int k = runStart; k < x; ++k) board[k][y].matched = true;
                }
                runStart = x;
            }
        }
    }
    for (int x = 0; x < BOARD_SIZE; x++) {
        int runStart = 0;
        for (int y = 1; y <= BOARD_SIZE; y++) {
            bool same = false;
            if (y < BOARD_SIZE && board[x][y].shape != NONE && board[x][y].shape == board[x][y - 1].shape && board[x][y].vanish < 0.999f && board[x][y - 1].vanish < 0.999f) same = true;
            if (!same) {
                int runLen = y - runStart;
                if (runLen >= 3) {
                    any = true;
                    for (int k = runStart; k < y; ++k) board[x][k].matched = true;
                }
                runStart = y;
            }
        }
    }

    if (any) {
        for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) {
            if (board[x][y].matched) board[x][y].vanish = 0.0f;
        }
    }
    return any;
}


void collapseAndRefill() {
    for (int x = 0; x < BOARD_SIZE; x++) {
        std::vector<Cell> kept;
        for (int y = 0; y < BOARD_SIZE; y++) {
            if (board[x][y].shape != NONE && board[x][y].vanish < 0.999f) {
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
        }
    }
}

bool areAdjacent(int x1, int y1, int x2, int y2) {
    int dx = abs(x1 - x2), dy = abs(y1 - y2);
    return (dx + dy) == 1;
}

void swapCells(int x1, int y1, int x2, int y2) {
    std::swap(board[x1][y1].shape, board[x2][y2].shape);
    std::swap(board[x1][y1].color, board[x2][y2].color);
    board[x1][y1].matched = board[x2][y2].matched = false;
    board[x1][y1].vanish = board[x2][y2].vanish = 0.0f;
}

void initBoardRandom() {
    for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) {
        Shape s = randomShape();
        board[x][y].shape = s;
        board[x][y].color = colorForShape(s);
        board[x][y].hover = 0.0f;
        board[x][y].targetHover = false;
        board[x][y].selected = false;
        board[x][y].matched = false;
        board[x][y].vanish = 0.0f;
    }
    for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) {
        if (x >= 2 && board[x][y].shape == board[x - 1][y].shape && board[x - 2][y].shape == board[x - 1][y].shape) {
            board[x][y].shape = randomShape();
            board[x][y].color = colorForShape(board[x][y].shape);
        }
        if (y >= 2 && board[x][y].shape == board[x][y - 1].shape && board[x][y - 2].shape == board[x][y - 1].shape) {
            board[x][y].shape = randomShape();
            board[x][y].color = colorForShape(board[x][y].shape);
        }
    }
}

int main() {
    srand((unsigned int)time(nullptr));

    if (!glfwInit()) {
        std::cerr << "GLFW init failed\n";
        return -1;
    }
    GLFWwindow* win = glfwCreateWindow(WINDOW_SIZE, WINDOW_SIZE, "Three in a Row - Prototype", NULL, NULL);
    if (!win) { glfwTerminate(); return -1; }
    glfwMakeContextCurrent(win);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    initBoardRandom();

    float cellSize = BOARD_VIS_SIZE / float(BOARD_SIZE);
    float half = BOARD_VIS_SIZE * 0.5f;
    float originX = -half;
    float originY = -half;

    bool hasSelection = false;
    int selX = -1, selY = -1;

    double lastTime = glfwGetTime();

    while (!glfwWindowShouldClose(win)) {
        double now = glfwGetTime();
        float dt = (float)(now - lastTime);
        if (dt > 0.05f) dt = 0.05f;
        lastTime = now;

        int fbW, fbH;
        glfwGetFramebufferSize(win, &fbW, &fbH);
        glViewport(0, 0, fbW, fbH);

        glClear(GL_COLOR_BUFFER_BIT);
        glLoadIdentity();


        glColor3f(0x9E / 255.0f, 0xBA / 255.0f, 0xD9 / 255.0f);
        glBegin(GL_QUADS);
        glVertex2f(-half, -half);
        glVertex2f(half, -half);
        glVertex2f(half, half);
        glVertex2f(-half, half);
        glEnd();

        glLineWidth(1.0f);
        glColor4f(1, 1, 1, 0.08f);
        glBegin(GL_LINES);
        for (int i = 0; i <= BOARD_SIZE; i++) {
            float gx = originX + i * cellSize;
            glVertex2f(gx, originY);
            glVertex2f(gx, originY + BOARD_VIS_SIZE);
        }
        for (int j = 0; j <= BOARD_SIZE; j++) {
            float gy = originY + j * cellSize;
            glVertex2f(originX, gy);
            glVertex2f(originX + BOARD_VIS_SIZE, gy);
        }
        glEnd();

        double mxp, myp;
        glfwGetCursorPos(win, &mxp, &myp);
        double mx = (mxp / fbW) * 2.0 - 1.0;
        double my = 1.0 - (myp / fbH) * 2.0;

        int hx = -1, hy = -1;
        if (ndcToCellIndex(mx, my, hx, hy, originX, originY, cellSize)) {
        }

        for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) {
            board[x][y].targetHover = (x == hx && y == hy);
        }

        static bool prevMouseDown = false;
        bool mouseDown = (glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS);
        if (mouseDown && !prevMouseDown) {
            int cx, cy;
            if (ndcToCellIndex(mx, my, cx, cy, originX, originY, cellSize)) {
                if (!hasSelection) {
                    selX = cx; selY = cy;
                    hasSelection = true;
                    board[selX][selY].selected = true;
                }
                else {
                    if (selX == cx && selY == cy) {
                        board[selX][selY].selected = false;
                        hasSelection = false;
                        selX = selY = -1;
                    }
                    else if (areAdjacent(selX, selY, cx, cy)) {
                        swapCells(selX, selY, cx, cy);
                        bool found = findAndMarkMatches();
                        if (!found) {
                            swapCells(selX, selY, cx, cy);
                        }
                        else {
                        }
                        board[selX][selY].selected = false;
                        hasSelection = false;
                        selX = selY = -1;
                    }
                    else {
                        board[selX][selY].selected = false;
                        selX = cx; selY = cy;
                        board[selX][selY].selected = true;
                    }
                }
            }
            else {
                if (hasSelection) {
                    board[selX][selY].selected = false;
                    hasSelection = false; selX = selY = -1;
                }
            }
        }
        prevMouseDown = mouseDown;


        for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) {
            Cell& c = board[x][y];
            float target = c.targetHover ? 1.0f : 0.0f;
            float t = 1.0f - expf(-HOVER_SPEED * dt);
            c.hover = lerp(c.hover, target, t);
            if (c.matched) {
                c.vanish += FADE_SPEED * dt;
                if (c.vanish >= 1.0f) {
                    c.shape = NONE;
                    c.vanish = 1.0f;
                    c.matched = false;
                }
            }
        }

        bool anyNone = false;
        for (int x = 0; x < BOARD_SIZE; x++) for (int y = 0; y < BOARD_SIZE; y++) if (board[x][y].shape == NONE) anyNone = true;
        if (anyNone) {
            collapseAndRefill();

            while (true) {
                if (!findAndMarkMatches()) break;
                break;
            }
        }

        for (int y = 0; y < BOARD_SIZE; y++) {
            for (int x = 0; x < BOARD_SIZE; x++) {
                float cx = originX + (x + 0.5f) * cellSize;
                float cy = originY + (y + 0.5f) * cellSize;
                drawCellVisual(board[x][y], cx, cy, cellSize);
            }
        }

        glfwSwapBuffers(win);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
