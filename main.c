#include "raylib.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "theme.h"

#define SCREEN_WIDTH 1920
#define SCREEN_HEIGHT 1080
#define GRID_SIZE 20
#define GRID_SPACING 40
#define ANIMATION_SPEED 2.0f  // Units per second

int panelWidth = 390;
float gridAlpha = 1.0f;

// TODO Matrix mult

typedef struct {
    float m[2][2];  // Matrix values
} Matrix2x2;

typedef struct {
    char text[16];
    int cursor;
    bool active;
    bool hasFocus;
} InputField;

// Global state
Matrix2x2 currentMatrix = {{{1, 0}, {0, 1}}};
Matrix2x2 targetMatrix = {{{1, 0}, {0, 1}}};
Matrix2x2 savedMatrix = {{{1, 0}, {0, 1}}};
bool hasSavedMatrix = false;
InputField fields[4];
int activeField = 0;
float animProgress = 1.0f;
bool animating = false;
bool showOriginalGrid = false;

// Three font sizes
Font fontLarge;   // 60px - for titles
Font fontMedium;  // 40px - for section headers
Font fontSmall;   // 20px - for body text
bool fontsLoaded = false;

Vector2 TransformPoint(Vector2 p, Matrix2x2 m) {
    return (Vector2){
        m.m[0][0] * p.x + m.m[0][1] * p.y,
        m.m[1][0] * p.x + m.m[1][1] * p.y
    };
}

Matrix2x2 lerpMatrix(Matrix2x2 a, Matrix2x2 b, float t) {
    Matrix2x2 result;
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) {
            result.m[i][j] = a.m[i][j] + (b.m[i][j] - a.m[i][j]) * t;
        }
    }
    return result;
}

Matrix2x2 swapMatrix(Matrix2x2 m) {
    Matrix2x2 result;
    // Swap the values within each column
    result.m[0][0] = m.m[1][0];
    result.m[0][1] = m.m[1][1];
    result.m[1][0] = m.m[0][0];
    result.m[1][1] = m.m[0][1];
    return result;
}

bool isIdentityMatrix(Matrix2x2 m) {
    return (fabs(m.m[0][0] - 1.0f) < 0.001f && 
            fabs(m.m[0][1]) < 0.001f &&
            fabs(m.m[1][0]) < 0.001f && 
            fabs(m.m[1][1] - 1.0f) < 0.001f);
}

Vector2 worldToScreen(Vector2 world) {
    float centerX = (SCREEN_WIDTH - panelWidth) / 2.0f + panelWidth;
    return (Vector2){
        centerX + world.x,
        SCREEN_HEIGHT / 2.0 - world.y
    };
}

void drawGrid(Matrix2x2 m, Color lineColor, Color xAxisColor, Color yAxisColor) {
    // Draw grid lines
    for (int i = -GRID_SIZE; i <= GRID_SIZE; i++) {
        if (i == 0) continue;
        
        // Vertical lines
        Vector2 p1 = TransformPoint((Vector2){i * GRID_SPACING, -GRID_SIZE * GRID_SPACING}, m);
        Vector2 p2 = TransformPoint((Vector2){i * GRID_SPACING, GRID_SIZE * GRID_SPACING}, m);
        DrawLineV(worldToScreen(p1), worldToScreen(p2), lineColor);
        
        // Horizontal lines
        p1 = TransformPoint((Vector2){-GRID_SIZE * GRID_SPACING, i * GRID_SPACING}, m);
        p2 = TransformPoint((Vector2){GRID_SIZE * GRID_SPACING, i * GRID_SPACING}, m);
        DrawLineV(worldToScreen(p1), worldToScreen(p2), lineColor);
    }
    
    // Draw axes (basis vectors scaled up)
    Vector2 origin = worldToScreen(TransformPoint((Vector2){0, 0}, m));
    Vector2 xAxis = worldToScreen(TransformPoint((Vector2){GRID_SPACING * 3, 0}, m));
    Vector2 yAxis = worldToScreen(TransformPoint((Vector2){0, GRID_SPACING * 3}, m));
    
    // X-axis (i-hat)
    DrawLineEx(origin, xAxis, 3.0f, xAxisColor);
    DrawCircleV(xAxis, 5, xAxisColor);
    
    // Y-axis (j-hat)
    DrawLineEx(origin, yAxis, 3.0f, yAxisColor);
    DrawCircleV(yAxis, 5, yAxisColor);
}

void initInputFields() {
    for (int i = 0; i < 4; i++) {
        strcpy(fields[i].text, i % 3 == 0 ? "1" : "0");
        fields[i].cursor = strlen(fields[i].text);
        fields[i].active = false;
        fields[i].hasFocus = false;
    }
    fields[0].active = true;
}

void updateInputField(InputField* field) {
    int key = GetCharPressed();
    while (key > 0) {
        if ((key >= '0' && key <= '9') || key == '.' || key == '-') {
            if (strlen(field->text) < 15) {
                if (strcmp(field->text, "0") == 0) {
                    field->text[0] = '\0';
                    field->cursor = 0;
                }
                
                int len = strlen(field->text);
                field->text[len] = (char)key;
                field->text[len + 1] = '\0';
                field->cursor = len + 1;
            }
        }
        key = GetCharPressed();
    }
    
    if (IsKeyPressed(KEY_BACKSPACE) && field->cursor > 0) {
        field->text[field->cursor - 1] = '\0';
        field->cursor--;
        
        if (strlen(field->text) == 0) {
            strcpy(field->text, "0");
            field->cursor = 1;
        }
    }
    
    if (IsKeyPressed(KEY_DELETE)) {
        strcpy(field->text, "0");
        field->cursor = 1;
    }
}

void drawInputField(InputField* field, int x, int y, int w, int h) {
    Color bgColor = field->active ? CT.modeline : CT.minibuffer;
    Color borderColor = field->active ? CT.cursor : CT.comment;
    Color textColor = CT.text;
    
    // Draw background
    DrawRectangleRounded((Rectangle){x, y, w, h}, 0.1f, 8, bgColor);
    DrawRectangleRoundedLines((Rectangle){x, y, w, h}, 0.1f, 8, borderColor);
    
    // Draw text using default font for input fields
    DrawText(field->text, x + 10, y + (h - 20) / 2, 20, textColor);
    
    // Draw cursor if active
    if (field->active && ((int)(GetTime() * 2) % 2)) {
        int textWidth = MeasureText(field->text, 20);
        DrawLine(x + 10 + textWidth, y + 8, x + 10 + textWidth, y + h - 8, CT.cursor);
    }
}

void applyMatrix() {
    targetMatrix.m[0][0] = atof(fields[0].text);
    targetMatrix.m[0][1] = atof(fields[1].text);
    targetMatrix.m[1][0] = atof(fields[2].text);
    targetMatrix.m[1][1] = atof(fields[3].text);
    
    animProgress = 0.0f;
    animating = true;
}

void updateFieldsFromMatrix(Matrix2x2 m) {
    snprintf(fields[0].text, 16, "%.3f", m.m[0][0]);
    snprintf(fields[1].text, 16, "%.3f", m.m[0][1]);
    snprintf(fields[2].text, 16, "%.3f", m.m[1][0]);
    snprintf(fields[3].text, 16, "%.3f", m.m[1][1]);
    
    for (int i = 0; i < 4; i++) {
        fields[i].cursor = strlen(fields[i].text);
    }
}

void drawPanel() {
    int padding = 25;
    
    // Draw main panel background with shadow effect
    DrawRectangle(0, 0, panelWidth, SCREEN_HEIGHT, CT.modeline);
    DrawRectangle(8, 8, panelWidth - 16, SCREEN_HEIGHT - 16, CT.bg);
    
    int yPos = 40;
    
    // Theme indicator at top
    DrawTextEx(fontSmall, "THEME: ", (Vector2){padding, yPos}, 20, 1.0f, CT.comment);
    float themeWidth = MeasureTextEx(fontSmall, "THEME: ", 20, 1.0f).x;
    DrawTextEx(fontSmall, getCurrentThemeName(), (Vector2){padding + themeWidth, yPos}, 20, 1.0f, CT.keyword);
    yPos += 50;
    
    // Main title
    DrawTextEx(fontMedium, "TRANSFORMATION", (Vector2){padding - 18, yPos}, 40, 1.0f, CT.variable);
    yPos += 45;
    DrawTextEx(fontMedium, "MATRIX", (Vector2){padding + 70, yPos}, 40, 1.0f, CT.variable);
    yPos += 60;
    
    // Matrix with proper vertical brackets
    int matrixX = padding + 30;
    int matrixY = yPos;
    int matrixWidth = 240;
    int matrixHeight = 120;
    
    // Draw large vertical brackets
    DrawTextEx(fontLarge, "[", (Vector2){matrixX - 30, matrixY + 27}, 60, 1.0f, CT.operator);
    DrawTextEx(fontLarge, "]", (Vector2){matrixX + matrixWidth - 9, matrixY + 27}, 60, 1.0f, CT.operator);
    
    // Matrix grid: 2x2 layout
    int cellWidth = 100;
    int cellHeight = 50;
    int cellSpacing = 20;
    
    // Row 1
    drawInputField(&fields[0], matrixX, matrixY, cellWidth, cellHeight);
    drawInputField(&fields[1], matrixX + cellWidth + cellSpacing, matrixY, cellWidth, cellHeight);
    
    // Row 2
    drawInputField(&fields[2], matrixX, matrixY + cellHeight + 10, cellWidth, cellHeight);
    drawInputField(&fields[3], matrixX + cellWidth + cellSpacing, matrixY + cellHeight + 10, cellWidth, cellHeight);
    
    yPos = matrixY + matrixHeight + 40;
    
    // Determinant section
    float det = targetMatrix.m[0][0] * targetMatrix.m[1][1] - 
                targetMatrix.m[0][1] * targetMatrix.m[1][0];
    
    DrawTextEx(fontMedium, "DETERMINANT", (Vector2){padding, yPos}, 40, 1.0f, CT.variable);
    yPos += 50;
    
    Color detColor = det == 0 ? CT.warning : (det < 0 ? CT.error : CT.success);
    DrawTextEx(fontMedium, TextFormat("%.3f", det), (Vector2){padding, yPos}, 40, 1.0f, detColor);
    yPos += 60;
    
    // Animation progress bar
    if (animating) {
        DrawTextEx(fontSmall, "ANIMATING", (Vector2){padding, yPos}, 20, 1.0f, CT.string);
        yPos += 30;
        
        int barWidth = panelWidth - 50;
        DrawRectangleRounded((Rectangle){padding, yPos, barWidth, 12}, 0.3f, 8, CT.comment);
        DrawRectangleRounded((Rectangle){padding, yPos, barWidth * animProgress, 12}, 0.3f, 8, CT.success);
        yPos += 30;
    }
    
    yPos += 20;
    
    // Controls section
    DrawTextEx(fontMedium, "CONTROLS", (Vector2){padding, yPos}, 40, 1.0f, CT.variable);
    yPos += 50;
    
    const char* controls[] = {
        "TAB       Cycle fields",
        "ENTER     Apply matrix", 
        "R         Reset/Restore",
        "I         Swap columns",
        "G         Toggle grid",
        "SPACE     Toggle anim",
        "+/-       Change theme",
        "DELETE    Clear field"
    };
    
    for (int i = 0; i < 8; i++) {
        DrawTextEx(fontSmall, controls[i], (Vector2){padding, yPos}, 20, 1.0f, CT.text);
        yPos += 28;
    }
    
    yPos += 20;
    
    // Legend section
    DrawTextEx(fontMedium, "LEGEND", (Vector2){padding, yPos}, 40, 1.0f, CT.variable);
    yPos += 50;
    
    // X-axis legend
    DrawRectangleRounded((Rectangle){padding, yPos, 16, 16}, 0.2f, 8, CT.function);
    DrawTextEx(fontSmall, "X-Axis (i-hat)", (Vector2){padding + 25, yPos - 2}, 20, 1.0f, CT.function);
    yPos += 30;
    
    // Y-axis legend
    DrawRectangleRounded((Rectangle){padding, yPos, 16, 16}, 0.2f, 8, CT.type);
    DrawTextEx(fontSmall, "Y-Axis (j-hat)", (Vector2){padding + 25, yPos - 2}, 20, 1.0f, CT.type);
    yPos += 30;
    
    // Original grid indicator
    if (showOriginalGrid) {
        DrawRectangleRounded((Rectangle){padding, yPos, 16, 16}, 0.2f, 8, CT.warning);
        DrawTextEx(fontSmall, "Original Grid", (Vector2){padding + 25, yPos - 2}, 20, 1.0f, CT.warning);
    }
}

int main(void) {
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Linear Algebra Transformation Visualizer");
    SetTargetFPS(0);

    // Load three fonts at different sizes
    fontLarge = LoadFontEx("./assets/poltab.bold-bold.ttf", 60, 0, 0);
    fontMedium = LoadFontEx("./assets/poltab.medium.ttf", 40, 0, 0);
    fontSmall = LoadFontEx("./assets/poltab.regular.ttf", 20, 0, 0);
    
    if (fontLarge.texture.id != 0 && fontMedium.texture.id != 0 && fontSmall.texture.id != 0) {
        fontsLoaded = true;
        printf("All custom fonts loaded successfully!\n");
    } else {
        printf("Failed to load one or more custom fonts\n");
    }
    
    initInputFields();
    initThemes();
    loadThemeByName("temple");

    double lastTime = GetTime();
    
    while (!WindowShouldClose()) {
        double currentTime = GetTime();
        float deltaTime = (float)(currentTime - lastTime);
        lastTime = currentTime;
        
        // Check for mouse click on close button
        Vector2 mousePos = GetMousePosition();
        Rectangle theButton = {SCREEN_WIDTH - 50, SCREEN_HEIGHT - 40, 40, 40};
        if (CheckCollisionPointRec(mousePos, theButton) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            break;
        }
        
        // Input handling
        if (IsKeyPressed(KEY_EQUAL)) nextTheme();
        if (IsKeyPressed(KEY_MINUS)) previousTheme();

        if (IsKeyPressed(KEY_TAB)) {
            fields[activeField].active = false;
            activeField = (activeField + 1) % 4;
            fields[activeField].active = true;
        }
        
        if (IsKeyPressed(KEY_ENTER)) {
            applyMatrix();
        }
        
        if (IsKeyPressed(KEY_R)) {
            if (isIdentityMatrix(targetMatrix) && hasSavedMatrix) {
                // Restore saved matrix
                updateFieldsFromMatrix(savedMatrix);
                applyMatrix();
            } else {
                // Save current matrix and reset to identity
                savedMatrix = targetMatrix;
                hasSavedMatrix = true;
                strcpy(fields[0].text, "1"); 
                strcpy(fields[1].text, "0");
                strcpy(fields[2].text, "0"); 
                strcpy(fields[3].text, "1");
                applyMatrix();
            }
        }
        
        if (IsKeyPressed(KEY_I)) {
            // Swap columns in the matrix
            Matrix2x2 swapped = swapMatrix(targetMatrix);
            updateFieldsFromMatrix(swapped);
            applyMatrix();
        }
        
        if (IsKeyPressed(KEY_G)) {
            showOriginalGrid = !showOriginalGrid;
        }
        
        if (IsKeyPressed(KEY_SPACE)) {
            animating = !animating;
        }
        
        updateInputField(&fields[activeField]);
        
        // Animation with deltaTime
        if (animating && animProgress < 1.0f) {
            animProgress += ANIMATION_SPEED * deltaTime;
            if (animProgress >= 1.0f) {
                animProgress = 1.0f;
                animating = false;
                currentMatrix = targetMatrix;
            }
        }
        
        // Smooth interpolation with easing
        float t = animProgress;
        float easeT = t * t * (3.0f - 2.0f * t);
        Matrix2x2 displayMatrix = lerpMatrix(currentMatrix, targetMatrix, easeT);
        
        // Drawing
        BeginDrawing();
        ClearBackground(CT.bg);
        
        // Draw original grid behind if enabled
        if (showOriginalGrid) {
            Matrix2x2 identity = {{{1, 0}, {0, 1}}};
            drawGrid(identity, ColorAlpha(CT.warning, 0.2f), 
                    ColorAlpha(CT.warning, 0.4f), ColorAlpha(CT.warning, gridAlpha));
        }
        
        // Draw transformed grid with different colors for each axis
        drawGrid(displayMatrix, CT.comment, CT.function, CT.type);
        
        // Draw UI panel
        drawPanel();
        
        // Status bar at bottom
        DrawRectangle(0, SCREEN_HEIGHT - 40, SCREEN_WIDTH, 40, CT.modeline);
        
        // FPS - fixed position
        DrawTextEx(fontSmall, TextFormat("FPS: %d", GetFPS()), 
                (Vector2){15, SCREEN_HEIGHT - 30}, 20, 1.0f, CT.text);
        
        // Original Grid status - fixed position
        const char* gridStatus = showOriginalGrid ? "ON" : "OFF";
        DrawTextEx(fontSmall, "Original Grid:", 
                (Vector2){150, SCREEN_HEIGHT - 30}, 20, 1.0f, CT.comment);
        DrawTextEx(fontSmall, gridStatus, 
                (Vector2){300, SCREEN_HEIGHT - 30}, 20, 1.0f, CT.keyword);
        
        // Close button - bottom right
        Rectangle closeButton = {SCREEN_WIDTH - 50, SCREEN_HEIGHT - 40, 50, 40};
        DrawRectangleRec(closeButton, CT.error);
        
        // Draw X on button
        float centerX = closeButton.x + closeButton.width / 2.0f;
        float centerY = closeButton.y + closeButton.height / 2.0f;
        float size = 12;
        DrawLineEx((Vector2){centerX - size, centerY - size}, 
                   (Vector2){centerX + size, centerY + size}, 2.0f, CT.bg);
        DrawLineEx((Vector2){centerX + size, centerY - size}, 
                   (Vector2){centerX - size, centerY + size}, 2.0f, CT.bg);
        
        EndDrawing();
    }
    
    // Unload fonts
    UnloadFont(fontLarge);
    UnloadFont(fontMedium);
    UnloadFont(fontSmall);
    
    CloseWindow();
    return 0;
}
