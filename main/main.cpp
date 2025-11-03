#include "raylib.h" 
#include "raymath.h"
#include <vector>
#include <iostream>
#include <string>
#include <fstream>

const int MAX_WIDTH = 600;
const int MAX_HEIGHT = 800;
const float damping = -0.05f;

// Состояния игры
enum GameState {
    TWO_PLAYERS_GAME,
    GAME_MODE_SELECTION
};

// Режимы игры
enum GameMode {
    FREE_KICK,
    PENALTY
};

// Структура для кнопки
struct Button {
    Rectangle bounds;
    const char* text;
    Color color;
    Color textColor;
};

// Структура для ворот
struct Goal {
    Rectangle leftPost;   // Левая штанга
    Rectangle rightPost;  // Правая штанга
    Rectangle crossbar;   // Перекладина
    float width;          // Ширина ворот
    float height;         // Высота ворот
    Vector2 position;     // Позиция ворот (центр)
};

// Структура для вратаря
struct Goalkeeper {
    Rectangle bounds;
    Vector2 position;
    Vector2 velocity;
    Vector2 startPosition;
    float width;
    float height;
    bool isJumping;
    float jumpTimer;
    Vector2 jumpDirection;
    Texture2D texture;    // Текстура вратаря
    int playerControlled; // 0 - AI, 1 - Игрок 1, 2 - Игрок 2
    float moveSpeed;      // Скорость движения для игрока
};

struct Circle {
    Vector2 position;
    Vector2 velocity;
    Vector2 accelerate;
    float radius;
    float weight;
    Vector2 startPosition; // Начальная позиция для возврата
    Vector2 hitPosition;   // Позиция удара для возврата при промахе
    bool hasSpin[4];       // Типы кручения: 0=влево, 1=вправо, 2=вверх, 3=вниз
    float spinForce[4];    // Сила каждого типа кручения
    Vector2 spinDirection[4]; // Направление каждого типа кручения
    int controllingPlayer; // Какой игрок управляет мячом (1 или 2)
    bool canMoveFreely;    // Может ли мяч свободно перемещаться
    Texture2D texture;     // Текстура мяча
    bool textureLoaded;    // Флаг загрузки текстуры
    bool wasBlockedByGoalkeeper; // Флаг, что мяч был заблокирован вратарем
    bool wasShot;          // Флаг, что по мячу был произведен удар
};

// Структура для анимации
struct Animation {
    bool active;
    float duration;
    float timer;
    Vector2 position;
    Vector2 velocity;
    float scale;
    float rotation;
    Color color;
    std::string text;
    Texture2D texture;
};

// Глобальные переменные
GameMode currentGameMode = FREE_KICK;

// Текстура для мяча
Texture2D ballTexture = { 0 };
bool ballTextureLoaded = false;

// Анимации
Animation goalAnimation = { false };

// Объявления функций
void DrawDirectionArrow(const Circle& circle, const Vector2& direction, float power, bool spinActive[4], const char* inputType);

// Функция для загрузки текстуры мяча
void LoadBallTexture() {
    const char* ballTexturePaths[] = {
        "ball.png",
        "ball_texture.png",
        "football.png",
        "soccer_ball.png",
        "ball.jpg",
        "football.jpg",
        "../ball.png",
        "assets/ball.png",
        "images/ball.png",
        NULL
    };

    std::cout << "Loading ball texture..." << std::endl;
    for (int i = 0; ballTexturePaths[i] != NULL; i++) {
        if (FileExists(ballTexturePaths[i])) {
            std::cout << "Found ball texture: " << ballTexturePaths[i] << std::endl;
            ballTexture = LoadTexture(ballTexturePaths[i]);
            if (ballTexture.id != 0) {
                ballTextureLoaded = true;
                std::cout << "Ball texture loaded successfully! Size: "
                    << ballTexture.width << "x" << ballTexture.height << std::endl;
                break;
            }
        }
    }

    if (!ballTextureLoaded) {
        std::cout << "No ball texture found. Using default white circle." << std::endl;
    }
}

// Функция для создания кнопки
Button CreateButton(float x, float y, float width, float height, const char* text, Color color, Color textColor) {
    Button button;
    button.bounds = { x, y, width, height };
    button.text = text;
    button.color = color;
    button.textColor = textColor;
    return button;
}

// Функция для проверки нажатия на кнопку
bool IsButtonClicked(Button button) {
    return CheckCollisionPointRec(GetMousePosition(), button.bounds) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
}

// Функция для отрисовки кнопки
void DrawButton(Button button) {
    DrawRectangleRec(button.bounds, button.color);
    DrawRectangleLinesEx(button.bounds, 2, WHITE);

    // Центрирование текста
    int textWidth = MeasureText(button.text, 20);
    int textHeight = 20;
    DrawText(button.text,
        button.bounds.x + button.bounds.width / 2 - textWidth / 2,
        button.bounds.y + button.bounds.height / 2 - textHeight / 2,
        20, button.textColor);
}

// Функция для создания ворот
Goal CreateGoal(float width, float height, Vector2 position) {
    Goal goal;
    goal.width = width;
    goal.height = height;
    goal.position = position;

    // Размеры штанг и перекладины
    float postWidth = 10.0f;
    float crossbarHeight = 10.0f;

    // Левая штанга
    goal.leftPost = {
        position.x - width / 2 - postWidth / 2,
        position.y - height / 2,
        postWidth,
        height
    };

    // Правая штанга
    goal.rightPost = {
        position.x + width / 2 - postWidth / 2,
        position.y - height / 2,
        postWidth,
        height
    };

    // Перекладина
    goal.crossbar = {
        position.x - width / 2,
        position.y - height / 2 - crossbarHeight / 2,
        width,
        crossbarHeight
    };

    return goal;
}

// Функция для создания вратаря
Goalkeeper CreateGoalkeeper(float width, float height, Vector2 position, const char* texturePath, int playerControlled = 0) {
    Goalkeeper keeper;
    keeper.width = width;
    keeper.height = height;
    keeper.position = position;
    keeper.startPosition = position;
    keeper.bounds = { position.x - width / 2, position.y - height / 2, width, height };
    keeper.velocity = { 0, 0 };
    keeper.isJumping = false;
    keeper.jumpTimer = 0;
    keeper.jumpDirection = { 0, 0 };
    keeper.playerControlled = playerControlled;
    keeper.moveSpeed = 300.0f; // Скорость движения для игрока

    // Загружаем текстуру вратаря
    Image image = LoadImage(texturePath);
    if (image.data != NULL) {
        keeper.texture = LoadTextureFromImage(image);
        UnloadImage(image);
    }
    else {
        // Если текстура не загрузилась, создаем пустую текстуру
        keeper.texture = { 0 };
    }

    return keeper;
}

// Функция для отрисовки мяча с текстурой
void DrawBall(const Circle& circle) {
    if (ballTextureLoaded && ballTexture.id != 0) {
        // Рассчитываем размер для отрисовки текстуры (диаметр мяча)
        float textureSize = circle.radius * 2;

        // Рисуем текстуру мяча
        Rectangle sourceRec = { 0, 0, (float)ballTexture.width, (float)ballTexture.height };
        Rectangle destRec = { circle.position.x, circle.position.y, textureSize, textureSize };
        Vector2 origin = { circle.radius, circle.radius };

        // Добавляем вращение в зависимости от скорости мяча
        float rotation = 0.0f;
        if (Vector2Length(circle.velocity) > 10.0f) {
            rotation = GetTime() * Vector2Length(circle.velocity) * 0.5f;
        }

        DrawTexturePro(ballTexture, sourceRec, destRec, origin, rotation, WHITE);
    }
    else {
        // Резервный вариант - белый круг
        DrawCircleV(circle.position, circle.radius, WHITE);
    }

    // Визуальный эффект кручения (рисуем поверх текстуры)
    bool anySpinActive = false;
    for (int i = 0; i < 4; i++) {
        if (circle.hasSpin[i] && circle.spinForce[i] > 0) {
            anySpinActive = true;
            break;
        }
    }

    if (anySpinActive) {
        for (int i = 0; i < 6; i++) {
            float angle = GetTime() * 15.0f + i * 60.0f * DEG2RAD;
            Vector2 particlePos = {
                circle.position.x + cosf(angle) * (circle.radius + 10),
                circle.position.y + sinf(angle) * (circle.radius + 10)
            };

            // Цвет частицы в зависимости от активных типов кручения
            Color particleColor = WHITE;
            if (circle.hasSpin[0] && circle.spinForce[0] > 0) particleColor = BLUE; // Влево
            if (circle.hasSpin[1] && circle.spinForce[1] > 0) particleColor = RED;  // Вправо
            if (circle.hasSpin[2] && circle.spinForce[2] > 0) particleColor = GREEN; // Вверх
            if (circle.hasSpin[3] && circle.spinForce[3] > 0) particleColor = YELLOW; // Вниз

            DrawCircleV(particlePos, 3, particleColor);
        }
    }
}

// Функция для запуска анимации гола
void StartGoalAnimation() {
    goalAnimation.active = true;
    goalAnimation.duration = 2.0f; // 2 секунды
    goalAnimation.timer = goalAnimation.duration;
    goalAnimation.position = { MAX_WIDTH / 2.0f, MAX_HEIGHT / 2.0f };
    goalAnimation.scale = 1.0f;
    goalAnimation.rotation = 0.0f;
    goalAnimation.color = YELLOW;
    goalAnimation.text = "GOOOOAL!";
}

// Функция для обновления анимаций
void UpdateAnimations(float deltaTime) {
    // Обновление анимации гола
    if (goalAnimation.active) {
        goalAnimation.timer -= deltaTime;

        // Пульсация текста
        goalAnimation.scale = 1.0f + sinf(GetTime() * 10.0f) * 0.2f;

        if (goalAnimation.timer <= 0) {
            goalAnimation.active = false;
        }
    }
}

// Функция для отрисовки анимаций
void DrawAnimations() {
    // Отрисовка анимации гола
    if (goalAnimation.active) {
        float alpha = goalAnimation.timer / goalAnimation.duration;
        Color textColor = Fade(goalAnimation.color, alpha);

        int fontSize = 60 + (int)(20.0f * (1.0f - goalAnimation.scale));
        const char* text = goalAnimation.text.c_str();
        int textWidth = MeasureText(text, fontSize);

        // Тень
        DrawText(text,
            goalAnimation.position.x - textWidth / 2 + 3,
            goalAnimation.position.y - fontSize / 2 + 3,
            fontSize, Fade(BLACK, alpha * 0.5f));

        // Основной текст
        DrawText(text,
            goalAnimation.position.x - textWidth / 2,
            goalAnimation.position.y - fontSize / 2,
            fontSize, textColor);

        // Эффект частиц
        for (int i = 0; i < 20; i++) {
            float angle = GetTime() * 5.0f + i * 18.0f * DEG2RAD;
            float distance = 100.0f * (1.0f - alpha);
            Vector2 particlePos = {
                goalAnimation.position.x + cosf(angle) * distance,
                goalAnimation.position.y + sinf(angle) * distance
            };
            DrawCircleV(particlePos, 3, Fade(YELLOW, alpha * 0.5f));
        }
    }
}

// Функция для отрисовки ворот
void DrawGoal(const Goal& goal) {
    // Рисуем левую штангу
    DrawRectangleRec(goal.leftPost, WHITE);
    // Рисуем правую штангу
    DrawRectangleRec(goal.rightPost, WHITE);
    // Рисуем перекладину
    DrawRectangleRec(goal.crossbar, WHITE);
}

// Функция для отрисовки вратаря
void DrawGoalkeeper(const Goalkeeper& keeper) {
    if (keeper.texture.id != 0) {
        // Рисуем текстуру вратаря
        Rectangle sourceRec = { 0, 0, (float)keeper.texture.width, (float)keeper.texture.height };
        Rectangle destRec = { keeper.position.x, keeper.position.y, keeper.width, keeper.height };
        Vector2 origin = { keeper.width / 2, keeper.height / 2 };
        DrawTexturePro(keeper.texture, sourceRec, destRec, origin, 0, WHITE);
    }
    else {
        // Резервный вариант - оранжевый прямоугольник
        DrawRectangleRec(keeper.bounds, ORANGE);
    }
}

// Функция для проверки столкновения круга с воротами
bool CheckGoalCollision(const Circle& circle, const Goal& goal, Vector2& normal) {
    // Проверяем столкновение с левой штангой
    if (CheckCollisionCircleRec(circle.position, circle.radius, goal.leftPost)) {
        normal = { 1.0f, 0.0f }; // Нормаль направлена вправо (от левой штанги)
        return true;
    }

    // Проверяем столкновение с правой штангой
    if (CheckCollisionCircleRec(circle.position, circle.radius, goal.rightPost)) {
        normal = { -1.0f, 0.0f }; // Нормаль направлена влево (от правой штанги)
        return true;
    }

    // Проверяем столкновение с перекладиной
    if (CheckCollisionCircleRec(circle.position, circle.radius, goal.crossbar)) {
        normal = { 0.0f, 1.0f }; // Нормаль направлена вниз (от перекладины)
        return true;
    }

    return false;
}

// Функция для проверки столкновения с вратарем
bool CheckGoalkeeperCollision(const Circle& circle, const Goalkeeper& keeper) {
    return CheckCollisionCircleRec(circle.position, circle.radius, keeper.bounds);
}

// Функция для обработки столкновения с вратарем
bool HandleGoalkeeperCollision(Circle& circle, Goalkeeper& keeper) {
    if (CheckGoalkeeperCollision(circle, keeper)) {
        // Вычисляем нормаль столкновения
        Vector2 normal = Vector2Normalize(Vector2Subtract(circle.position, keeper.position));

        // Отражение мяча от вратаря
        float dotProduct = Vector2DotProduct(circle.velocity, normal);

        if (dotProduct < 0) {
            // Отражение скорости относительно нормали
            circle.velocity = Vector2Subtract(circle.velocity,
                Vector2Scale(normal, 2.0f * dotProduct));

            // Добавляем затухание
            circle.velocity = Vector2Scale(circle.velocity, 0.8f);

            // Немного отодвигаем мяч от вратаря
            circle.position = Vector2Add(circle.position, Vector2Scale(normal, 5.0f));

            // Устанавливаем флаг, что мяч был заблокирован вратарем
            circle.wasBlockedByGoalkeeper = true;
            return true; // Возвращаем true, если было столкновение
        }
    }
    return false; // Не было столкновения
}

// Функция для обработки столкновения с воротами
void HandleGoalCollision(Circle& circle, const Goal& goal) {
    Vector2 normal;
    if (CheckGoalCollision(circle, goal, normal)) {
        // Отскок от ворот
        float dotProduct = Vector2DotProduct(circle.velocity, normal);

        // Если круг движется в направлении препятствия
        if (dotProduct < 0) {
            // Отражение скорости относительно нормали
            circle.velocity = Vector2Subtract(circle.velocity,
                Vector2Scale(normal, 2.0f * dotProduct));

            // Добавляем затухание
            circle.velocity = Vector2Scale(circle.velocity, 0.9f);

            // Немного отодвигаем круг от препятствия чтобы избежать залипания
            circle.position = Vector2Add(circle.position, Vector2Scale(normal, 2.0f));
        }
    }
}

// Функция для проверки пересечения линии ворот
bool CheckGoalLineCrossing(const Circle& circle, const Goal& goal) {
    // Высота линии ворот (уровень перекладины)
    float goalLineY = goal.position.y - goal.height / 2;

    // Проверяем, пересек ли мяч линию ворот (с учетом радиуса)
    if (circle.position.y - circle.radius <= goalLineY) {
        // Проверяем, пролетел ли мяч между штангами
        float leftPostX = goal.position.x - goal.width / 2;
        float rightPostX = goal.position.x + goal.width / 2;

        // Если мяч пересек линию и не попал между штангами
        if (circle.position.x < leftPostX || circle.position.x > rightPostX) {
            return true;
        }
    }
    return false;
}

// Функция для проверки касания зеленой линии (гол)
bool CheckGreenLineTouch(const Circle& circle, const Goal& goal) {
    // Высота зеленой линии (выше желтой на 50 пикселей)
    float greenLineY = goal.position.y + goal.height / 2 - 50.0f;

    // Проверяем, коснулся ли мяч зеленой линии
    if (abs(circle.position.y - greenLineY) <= circle.radius) {
        // Проверяем, находится ли мяч между штангами
        float leftPostX = goal.position.x - goal.width / 2;
        float rightPostX = goal.position.x + goal.width / 2;

        // Если мяч коснулся зеленой линии и находится между штангами
        if (circle.position.x >= leftPostX && circle.position.x <= rightPostX) {
            return true;
        }
    }
    return false;
}

// Функция для проверки полного залета мяча в ворота
bool CheckCompleteGoal(const Circle& circle, const Goal& goal) {
    // Высота внутренней линии ворот (на уровне ника штанг)
    float innerLineY = goal.position.y + goal.height / 2;

    // Проверяем, пересек ли мяч внутреннюю линию ворот
    if (circle.position.y - circle.radius <= innerLineY) {
        // Проверяем, пролетел ли мяч между штангами
        float leftPostX = goal.position.x - goal.width / 2;
        float rightPostX = goal.position.x + goal.width / 2;

        // Если мяч пересек внутреннюю линию и попал между штангами
        if (circle.position.x >= leftPostX && circle.position.x <= rightPostX) {
            return true;
        }
    }
    return false;
}

// Функция для проверки касания ГОРИЗОНТАЛЬНЫХ белых линий СБОКУ ОТ ШТАНГ
bool CheckSideLinesCollision(const Circle& circle, const Goal& goal) {
    // Высота линии (уровень низа штанг)
    float lineY = goal.position.y + goal.height / 2;

    // Проверяем, находится ли мяч на уровне линии
    if (abs(circle.position.y - lineY) <= circle.radius) {
        // Левая ГОРИЗОНТАЛЬНАЯ белая линия СЛЕВА от левой штанги (прилегает к воротам)
        float leftLineStartX = 0;
        float leftLineEndX = goal.position.x - goal.width / 2; // Теперь прилегает к левой штанге
        if (circle.position.x >= leftLineStartX && circle.position.x <= leftLineEndX) {
            return true;
        }

        // Правая ГОРИЗОНТАЛЬНАЯ белая линия СПРАВА от правой штанги (прилегает к воротам)
        float rightLineStartX = goal.position.x + goal.width / 2;
        float rightLineEndX = MAX_WIDTH;
        if (circle.position.x >= rightLineStartX && circle.position.x <= rightLineEndX) {
            return true;
        }
    }
    return false;
}

// Функция для прыжка вратаря (AI)
void MakeGoalkeeperJump(Goalkeeper& keeper) {
    if (!keeper.isJumping && keeper.playerControlled == 0) {
        keeper.isJumping = true;
        keeper.jumpTimer = 0.5f; // Время прыжка в секундах

        // Случайное направление прычка (влево, вправо или по центру)
        int direction = GetRandomValue(0, 2);
        switch (direction) {
        case 0: // Прыжок влево
            keeper.jumpDirection = { -1.0f, 0.0f };
            break;
        case 1: // Прыжок вправо
            keeper.jumpDirection = { 1.0f, 0.0f };
            break;
        case 2: // Остаться по центру (небольшой прыжок на месте)
            keeper.jumpDirection = { 0.0f, -0.5f };
            break;
        }

        // Начальная скорость прыжка
        keeper.velocity = Vector2Scale(keeper.jumpDirection, 200.0f); // Уменьшил скорость прычка
    }
}

// Функция для обновления вратаря с поддержкой джойстика
void UpdateGoalkeeper(Goalkeeper& keeper, float deltaTime) {
    if (keeper.playerControlled == 0) {
        // AI вратарь
        if (keeper.isJumping) {
            // Обновляем таймер прыжка
            keeper.jumpTimer -= deltaTime;

            // Обновляем позицию
            keeper.position = Vector2Add(keeper.position, Vector2Scale(keeper.velocity, deltaTime));

            // Добавляем гравитацию
            keeper.velocity.y += 400.0f * deltaTime; // Уменьшил гравитацию

            // ОГРАНИЧИВАЕМ ПОЗИЦИЮ ВРАТАРЯ В ПРЕДЕЛАх ВОРОТ (уже границы)
            float goalLeft = keeper.startPosition.x - 50; // Левая граница ворот (уже)
            float goalRight = keeper.startPosition.x + 50; // Правая граница ворот (уже)
            float goalTop = keeper.startPosition.y - 20; // Верхняя граница
            float goalBottom = keeper.startPosition.y + 20; // Нижняя граница

            // Ограничение по горизонтали
            if (keeper.position.x < goalLeft) {
                keeper.position.x = goalLeft;
                keeper.velocity.x = -keeper.velocity.x * 0.3f; // Сильнее гасим скорость
            }
            if (keeper.position.x > goalRight) {
                keeper.position.x = goalRight;
                keeper.velocity.x = -keeper.velocity.x * 0.3f; // Сильнее гасим скорость
            }

            // Ограничение по вертикали
            if (keeper.position.y < goalTop) {
                keeper.position.y = goalTop;
                keeper.velocity.y = -keeper.velocity.y * 0.3f;
            }
            if (keeper.position.y > goalBottom) {
                keeper.position.y = goalBottom;
                keeper.velocity.y = -keeper.velocity.y * 0.3f;
            }

            // Завершение прыжка
            if (keeper.jumpTimer <= 0) {
                keeper.isJumping = false;
                // Плавное возвращение на стартовую позицию
                Vector2 direction = Vector2Subtract(keeper.startPosition, keeper.position);
                if (Vector2Length(direction) > 2.0f) { // Более точное возвращение
                    keeper.velocity = Vector2Scale(Vector2Normalize(direction), 150.0f); // Медленнее возвращение
                }
                else {
                    keeper.velocity = { 0, 0 };
                    keeper.position = keeper.startPosition;
                }
            }
        }
        else {
            // Плавное возвращение на стартовую позицию
            Vector2 direction = Vector2Subtract(keeper.startPosition, keeper.position);
            if (Vector2Length(direction) > 2.0f) {
                keeper.velocity = Vector2Scale(Vector2Normalize(direction), 150.0f);
                keeper.position = Vector2Add(keeper.position, Vector2Scale(keeper.velocity, deltaTime));
            }
            else {
                keeper.velocity = { 0, 0 };
                keeper.position = keeper.startPosition;
            }
        }
    }
    else {
        // Игрок управляет вратарем
        Vector2 newVelocity = { 0, 0 };

        // Определяем номер джойстика в зависимости от игрока
        int gamepadNumber = (keeper.playerControlled == 1) ? 0 : 1;

        // Проверяем подключен ли джойстик
        if (IsGamepadAvailable(gamepadNumber)) {
            // Управление джойстиком
            float leftX = GetGamepadAxisMovement(gamepadNumber, GAMEPAD_AXIS_LEFT_X);
            float leftY = GetGamepadAxisMovement(gamepadNumber, GAMEPAD_AXIS_LEFT_Y);

            // Применяем мертвую зону
            if (fabs(leftX) > 0.2f) newVelocity.x = leftX * keeper.moveSpeed;
            if (fabs(leftY) > 0.2f) newVelocity.y = leftY * keeper.moveSpeed;

            // Прыжок на кнопке A (0) джойстика
            if (IsGamepadButtonPressed(gamepadNumber, GAMEPAD_BUTTON_RIGHT_FACE_DOWN) && !keeper.isJumping) {
                keeper.isJumping = true;
                keeper.jumpTimer = 0.3f;
                keeper.velocity.y = -300.0f; // Прыжок вверх
            }
        }
        else {
            // Резервное управление клавиатурой
            if (keeper.playerControlled == 1) {
                // Игрок 1 - стрелки
                if (IsKeyDown(KEY_LEFT)) newVelocity.x = -keeper.moveSpeed;
                if (IsKeyDown(KEY_RIGHT)) newVelocity.x = keeper.moveSpeed;
                if (IsKeyDown(KEY_UP)) newVelocity.y = -keeper.moveSpeed;
                if (IsKeyDown(KEY_DOWN)) newVelocity.y = keeper.moveSpeed;
                if (IsKeyPressed(KEY_RIGHT_CONTROL) && !keeper.isJumping) {
                    keeper.isJumping = true;
                    keeper.jumpTimer = 0.3f;
                    keeper.velocity.y = -300.0f;
                }
            }
            else {
                // Игрок 2 - WASD
                if (IsKeyDown(KEY_A)) newVelocity.x = -keeper.moveSpeed;
                if (IsKeyDown(KEY_D)) newVelocity.x = keeper.moveSpeed;
                if (IsKeyDown(KEY_W)) newVelocity.y = -keeper.moveSpeed;
                if (IsKeyDown(KEY_S)) newVelocity.y = keeper.moveSpeed;
                if (IsKeyPressed(KEY_LEFT_CONTROL) && !keeper.isJumping) {
                    keeper.isJumping = true;
                    keeper.jumpTimer = 0.3f;
                    keeper.velocity.y = -300.0f;
                }
            }
        }

        // Обновление прыжка
        if (keeper.isJumping) {
            keeper.jumpTimer -= deltaTime;
            keeper.velocity.y += 600.0f * deltaTime; // Гравитация

            if (keeper.jumpTimer <= 0 && keeper.position.y >= keeper.startPosition.y) {
                keeper.isJumping = false;
                keeper.velocity.y = 0;
                keeper.position.y = keeper.startPosition.y;
            }
        }

        // Применяем скорость движения
        if (!keeper.isJumping) {
            keeper.velocity = newVelocity;
        }

        // Обновляем позицию
        keeper.position = Vector2Add(keeper.position, Vector2Scale(keeper.velocity, deltaTime));

        // Ограничиваем позицию вратаря в пределах ворот
        float goalLeft = keeper.startPosition.x - 70;
        float goalRight = keeper.startPosition.x + 70;
        float goalTop = keeper.startPosition.y - 40;
        float goalBottom = keeper.startPosition.y + 40;

        if (keeper.position.x < goalLeft) keeper.position.x = goalLeft;
        if (keeper.position.x > goalRight) keeper.position.x = goalRight;
        if (keeper.position.y < goalTop) keeper.position.y = goalTop;
        if (keeper.position.y > goalBottom) keeper.position.y = goalBottom;
    }

    // Обновляем границы вратаря
    keeper.bounds.x = keeper.position.x - keeper.width / 2;
    keeper.bounds.y = keeper.position.y - keeper.height / 2;
}

// Функция для применения крученого удара с комбинациями
void ApplySpin(Circle& circle, const Vector2& direction, bool spinActive[4]) {
    // Сбрасываем все типы кручения
    for (int i = 0; i < 4; i++) {
        circle.hasSpin[i] = false;
        circle.spinForce[i] = 0.0f;
    }

    // Применяем активные типы кручения
    for (int i = 0; i < 4; i++) {
        if (spinActive[i]) {
            circle.hasSpin[i] = true;
            circle.spinForce[i] = 50.0f; // УМЕНЬШЕНО: было 80.0f

            // Устанавливаем направление для каждого типа
            switch (i) {
            case 0: // Кручение влево (против часовой стрелки)
                circle.spinDirection[i] = { direction.y, -direction.x };
                break;
            case 1: // Кручение вправо (по часовой стрелке)
                circle.spinDirection[i] = { -direction.y, direction.x };
                break;
            case 2: // Верхнее кручение (подкрутка вверх)
                circle.spinDirection[i] = { 0, -1 };
                break;
            case 3: // Нижнее кручение (подкрутка вниз)
                circle.spinDirection[i] = { 0, 1 };
                break;
            }

            // Нормализуем направление кручения
            circle.spinDirection[i] = Vector2Normalize(circle.spinDirection[i]);
        }
    }
}

// Функция для обновления кручения мяча
void UpdateSpin(Circle& circle, float deltaTime) {
    for (int i = 0; i < 4; i++) {
        if (circle.hasSpin[i] && circle.spinForce[i] > 0) {
            // ПРИМЕНЯЕМ КРУЧЕНИЕ К СКОРОСТИ МЯЧА КАЖДЫЙ КАДР
            Vector2 spinEffect = Vector2Scale(circle.spinDirection[i], circle.spinForce[i] * deltaTime);
            circle.velocity = Vector2Add(circle.velocity, spinEffect);

            // Постепенно уменьшаем силу кручения (медленнее)
            circle.spinForce[i] -= 40.0f * deltaTime; // УМЕНЬШЕНО: было 60.0f

            if (circle.spinForce[i] <= 0) {
                circle.hasSpin[i] = false;
                circle.spinForce[i] = 0;
            }
        }
    }
}

int GenerateCircles(std::vector<Circle>& circles, int count = 1, float radius = 15.0f,
    int minVelocity = 0, int maxVelocity = 0, GameMode mode = FREE_KICK) {
    for (int i = 0; i < count; i++)
    {
        Vector2 velocity = {
           GetRandomValue(minVelocity,maxVelocity),
           GetRandomValue(minVelocity,maxVelocity)
        };
        Vector2 accelerate = { 0,0 };
        float weight = radius / 3;

        // Позиция мяча в зависимости от режима
        Vector2 position;
        if (mode == PENALTY) {
            // Для пенальти - фиксированная позиция
            position = {
                MAX_WIDTH / 2.0f,
                MAX_HEIGHT - 150.0f  // Фиксированная позиция для пенальти
            };
        }
        else {
            // Для свободного удара - начальная позиция как раньше
            position = {
                MAX_WIDTH / 2.0f,
                MAX_HEIGHT / 2.0f + 100
            };
        }

        Circle newCircle = { position,velocity,accelerate,radius,weight,position,position };
        for (int j = 0; j < 4; j++) {
            newCircle.hasSpin[j] = false;
            newCircle.spinForce[j] = 0.0f;
            newCircle.spinDirection[j] = { 0, 0 };
        }
        newCircle.controllingPlayer = 1; // По умолчанию управляет игрок 1
        newCircle.canMoveFreely = (mode == FREE_KICK); // В свободном ударе можно перемещать мяч
        newCircle.texture = { 0 };
        newCircle.textureLoaded = false;
        newCircle.wasBlockedByGoalkeeper = false; // Инициализируем новый флаг
        newCircle.wasShot = false; // Инициализируем флаг удара
        circles.push_back(newCircle);
    }
    return count;
}

void StaticCollisionResolution(Circle& a, Circle& b) {
    Vector2 delta = {
        b.position.x - a.position.x,
        b.position.y - a.position.y
    };
    float distance = Vector2Length(delta);
    float overlap = distance - a.radius + b.radius;
    Vector2 direction = Vector2Scale(Vector2Normalize(delta), overlap / 2.0);
    a.position = Vector2Add(a.position, direction);
    b.position = Vector2Add(b.position, Vector2Negate(direction));
}

void DynamicCollisionResolution(Circle& a, Circle& b) {
    Vector2 first = a.position;
    Vector2 second = b.position;
    //оси столкновения - нормаль и касательная
    Vector2 dir = Vector2Subtract(second, first);
    Vector2 normal = Vector2Normalize(dir);
    Vector2 tangent = { -normal.y,normal.x };
    //Проекции на оси столкновения
    float dpNormA = Vector2DotProduct(a.velocity, normal);
    float dpNormB = Vector2DotProduct(b.velocity, normal);
    float dpTangA = Vector2DotProduct(a.velocity, tangent);
    float dpTangB = Vector2DotProduct(b.velocity, tangent);
    //Сохранение импульса в 1мерном пространстве
    float p1 = (dpNormA * (a.weight - b.weight) + 2 * b.weight * dpNormB) / (a.weight + b.weight);
    float p2 = (dpNormB * (b.weight - a.weight) + 2 * a.weight * dpNormA) / (a.weight + b.weight);
    //Применяем измененный импульс к скоростям кругов
    a.velocity = Vector2Add(Vector2Scale(tangent, dpTangA), Vector2Scale(normal, p1));
    b.velocity = Vector2Add(Vector2Scale(tangent, dpTangB), Vector2Scale(normal, p2));
}

void HandleCollision(std::vector<std::pair<Circle*, Circle*>>& collisions, Circle& a, Circle& b) {
    Vector2 delta = { b.position.x - a.position.x,b.position.y - a.position.y, };
    float distance = Vector2Length(delta);
    float minDistance = a.radius + b.radius;
    if (distance < minDistance) {
        StaticCollisionResolution(a, b);
        Circle* pa = &a;
        Circle* pb = &b;
        collisions.push_back({ pa,pb });
    }
}

// Функция для проверки вылета за границы
bool IsCircleOutOfBounds(const Circle& circle) {
    return circle.position.x < -circle.radius ||
        circle.position.x > MAX_WIDTH + circle.radius ||
        circle.position.y < -circle.radius ||
        circle.position.y > MAX_HEIGHT + circle.radius;
}

// Функция для возврата круга на стартовую позицию
void ResetCircle(Circle& circle, GameMode mode) {
    if (mode == PENALTY) {
        // В режиме пенальти всегда возвращаем на фиксированную позицию
        circle.position = { MAX_WIDTH / 2.0f, MAX_HEIGHT - 150.0f };
    }
    else {
        // В режиме свободного удара возвращаем на стартовую позицию
        circle.position = circle.startPosition;
    }

    circle.velocity = { 0, 0 };
    circle.accelerate = { 0, 0 };
    for (int i = 0; i < 4; i++) {
        circle.hasSpin[i] = false;
        circle.spinForce[i] = 0.0f;
        circle.spinDirection[i] = { 0, 0 };
    }
    circle.canMoveFreely = true;
    circle.wasBlockedByGoalkeeper = false; // Сбрасываем флаг при сбросе мяча
    circle.wasShot = false; // Сбрасываем флаг удара
}

// Функция для возврата круга в точку удара
void ResetToHitPosition(Circle& circle, GameMode mode) {
    if (mode == PENALTY) {
        // В режиме пенальти всегда возвращаем на фиксированную позицию
        circle.position = { MAX_WIDTH / 2.0f, MAX_HEIGHT - 150.0f };
    }
    else {
        // В режиме свободного удара возвращаем в точку удара
        circle.position = circle.hitPosition;
    }

    circle.velocity = { 0, 0 };
    circle.accelerate = { 0, 0 };
    for (int i = 0; i < 4; i++) {
        circle.hasSpin[i] = false;
        circle.spinForce[i] = 0.0f;
        circle.spinDirection[i] = { 0, 0 };
    }
    circle.canMoveFreely = true;
    circle.wasBlockedByGoalkeeper = false; // Сбрасываем флаг при сбросе мяча
    circle.wasShot = false; // Сбрасываем флаг удара
}

// Функция для обработки столкновений со стенами экрана
void HandleWallCollision(Circle& circle) {
    // Столкновение с левой стеной
    if (circle.position.x - circle.radius < 0) {
        circle.position.x = circle.radius;
        circle.velocity.x = -circle.velocity.x * 0.9f;
    }
    // Столкновение с правой стеной
    else if (circle.position.x + circle.radius > MAX_WIDTH) {
        circle.position.x = MAX_WIDTH - circle.radius;
        circle.velocity.x = -circle.velocity.x * 0.9f;
    }

    // Столкновение с верхней стеной
    if (circle.position.y - circle.radius < 0) {
        circle.position.y = circle.radius;
        circle.velocity.y = -circle.velocity.y * 0.9f;
    }
    // Столкновение с нижней стеной
    else if (circle.position.y + circle.radius > MAX_HEIGHT) {
        circle.position.y = MAX_HEIGHT - circle.radius;
        circle.velocity.y = -circle.velocity.y * 0.9f;
    }
}

// Функция для отрисовки стрелки направления удара для мыши
void DrawMouseDirectionArrow(const Circle& circle, const Vector2& mousePosition, bool isDragging, bool spinActive[4]) {
    if (isDragging) {
        // Вычисляем направление и силу удара
        Vector2 direction = Vector2Subtract(mousePosition, circle.position);
        float distance = Vector2Length(direction);

        // Ограничиваем максимальную дистанцию для контроля силы
        float maxDistance = 150.0f;
        float power = (distance > maxDistance) ? 1.0f : distance / maxDistance;

        DrawDirectionArrow(circle, direction, power, spinActive, "MOUSE");
    }
}

// Функция для отрисовки стрелки направления удара для джойстика
void DrawGamepadDirectionArrow(const Circle& circle, bool spinActive[4], int gamepadNumber) {
    if (IsGamepadAvailable(gamepadNumber)) {
        // Получаем данные с правого стика для направления
        float rightX = GetGamepadAxisMovement(gamepadNumber, GAMEPAD_AXIS_RIGHT_X);
        float rightY = GetGamepadAxisMovement(gamepadNumber, GAMEPAD_AXIS_RIGHT_Y);

        // Получаем силу нажатия R2 для мощности
        float r2Value = GetGamepadAxisMovement(gamepadNumber, GAMEPAD_AXIS_RIGHT_TRIGGER);

        // Если правый стик используется или R2 нажат, показываем стрелку
        if (fabs(rightX) > 0.1f || fabs(rightY) > 0.1f || r2Value > 0.1f) {
            Vector2 direction = { rightX, rightY };

            // Если стик не используется, направление по умолчанию - вверх
            if (Vector2Length(direction) < 0.1f) {
                direction.x = 0;
                direction.y = -1;
            }

            // Нормализуем направление
            direction = Vector2Normalize(direction);

            // Мощность зависит от R2 или длины вектора стика
            float power = (r2Value > 0.1f) ? r2Value : Vector2Length(Vector2{ rightX, rightY });

            DrawDirectionArrow(circle, direction, power, spinActive, "GAMEPAD");
        }
    }
}

// Общая функция для отрисовки стрелки направления
void DrawDirectionArrow(const Circle& circle, const Vector2& direction, float power, bool spinActive[4], const char* inputType) {
    // Определяем цвет стрелки в зависимости от силы
    Color arrowColor;
    if (power < 0.33f) {
        arrowColor = GREEN;      // Слабый удар
    }
    else if (power < 0.66f) {
        arrowColor = YELLOW;     // Средний удар
    }
    else {
        arrowColor = RED;        // Сильный удар
    }

    // Добавляем эффект для комбинированного кручения
    int activeSpins = 0;
    for (int i = 0; i < 4; i++) {
        if (spinActive[i]) activeSpins++;
    }

    if (activeSpins > 1) {
        arrowColor = PURPLE; // Комбинированное кручение - фиолетовый
    }
    else if (activeSpins == 1) {
        if (spinActive[0]) arrowColor = BLUE;      // Влево - синий
        else if (spinActive[1]) arrowColor = ORANGE; // Вправо - оранжевый
        else if (spinActive[2]) arrowColor = SKYBLUE; // Вверх - голубой
        else if (spinActive[3]) arrowColor = PINK;   // Вниз - розовый
    }

    // Нормализуем направление (на всякий случай)
    Vector2 normalizedDirection = Vector2Normalize(direction);

    // Фиксированный размер стрелки
    float arrowLength = 40.0f; // Длина стрелки
    float arrowHeadLength = 15.0f; // Длина головы стрелки
    float arrowHeadAngle = 30.0f * DEG2RAD; // Угол головы стрелки

    // Начальная точка стрелки (у мяча)
    Vector2 startPoint = circle.position;

    // Конечная точка стрелки (в направлении удара)
    Vector2 endPoint = {
        startPoint.x + normalizedDirection.x * arrowLength,
        startPoint.y + normalizedDirection.y * arrowLength
    };

    // Рисуем линию стрелки
    DrawLineEx(startPoint, endPoint, 3.0f, arrowColor);

    // Рисуем голову стрелки (треугольник)
    Vector2 arrowHead1 = {
        endPoint.x - arrowHeadLength * cosf(atan2f(normalizedDirection.y, normalizedDirection.x) + arrowHeadAngle),
        endPoint.y - arrowHeadLength * sinf(atan2f(normalizedDirection.y, normalizedDirection.x) + arrowHeadAngle)
    };

    Vector2 arrowHead2 = {
        endPoint.x - arrowHeadLength * cosf(atan2f(normalizedDirection.y, normalizedDirection.x) - arrowHeadAngle),
        endPoint.y - arrowHeadLength * sinf(atan2f(normalizedDirection.y, normalizedDirection.x) - arrowHeadAngle)
    };

    // Рисуем треугольник головы стрелки
    DrawTriangle(endPoint, arrowHead1, arrowHead2, arrowColor);

    // Отображаем текстовую информацию о силе
    const char* powerText;
    if (power < 0.33f) {
        powerText = "LOW POWER";
    }
    else if (power < 0.66f) {
        powerText = "MEDIUM POWER";
    }
    else {
        powerText = "HIGH POWER";
    }

    // Отображаем тип кручения если есть
    std::string spinText = "";
    if (activeSpins == 1) {
        if (spinActive[0]) spinText = " + LEFT SPIN";
        else if (spinActive[1]) spinText = " + RIGHT SPIN";
        else if (spinActive[2]) spinText = " + TOP SPIN";
        else if (spinActive[3]) spinText = " + BACK SPIN";
    }
    else if (activeSpins > 1) {
        spinText = " + COMBO SPIN";
    }

    // Позиция текста (над мячом)
    Vector2 textPosition = { circle.position.x - 50, circle.position.y - 60 };
    DrawText(powerText, textPosition.x, textPosition.y, 15, arrowColor);

    if (!spinText.empty()) {
        DrawText(spinText.c_str(), textPosition.x, textPosition.y + 15, 15, arrowColor);
    }

    // Отображаем тип управления
    DrawText(inputType, textPosition.x, textPosition.y - 15, 12, WHITE);
}

// Функция для отрисовки выбора режима игры
void DrawGameModeSelection(Button freeKickButton, Button penaltyButton) {
    DrawText("SELECT GAME MODE", MAX_WIDTH / 2 - MeasureText("SELECT GAME MODE", 40) / 2, 100, 40, WHITE);

    DrawText("FREE KICK:", MAX_WIDTH / 2 - MeasureText("FREE KICK:", 25) / 2, 170, 25, GREEN);
    DrawText("- Move ball anywhere", MAX_WIDTH / 2 - MeasureText("- Move ball anywhere", 20) / 2, 200, 20, WHITE);
    DrawText("- Multiple shots allowed", MAX_WIDTH / 2 - MeasureText("- Multiple shots allowed", 20) / 2, 225, 20, WHITE);

    DrawText("PENALTY:", MAX_WIDTH / 2 - MeasureText("PENALTY:", 25) / 2, 270, 25, YELLOW);
    DrawText("- Fixed ball position", MAX_WIDTH / 2 - MeasureText("- Fixed ball position", 20) / 2, 300, 20, WHITE);
    DrawText("- One shot per round", MAX_WIDTH / 2 - MeasureText("- One shot per round", 20) / 2, 325, 20, WHITE);

    DrawButton(freeKickButton);
    DrawButton(penaltyButton);
}

// Функция для отрисовки счета в режиме двух игроков
void DrawTwoPlayersScore(int player1Score, int player2Score) {
    DrawText(TextFormat("PLAYER 1: %d", player1Score), 10, 10, 20, BLUE);
    DrawText(TextFormat("PLAYER 2: %d", player2Score), MAX_WIDTH - 150, 10, 20, RED);
}

// Функция для отрисовки текущего режима игры
void DrawGameModeInfo(GameMode mode) {
    const char* modeText = (mode == FREE_KICK) ? "FREE KICK" : "PENALTY";
    Color modeColor = (mode == FREE_KICK) ? GREEN : YELLOW;

    DrawText(TextFormat("MODE: %s", modeText), MAX_WIDTH / 2 - MeasureText(TextFormat("MODE: %s", modeText), 20) / 2, 70, 20, modeColor);
}

// Функция для проверки управления джойстиком бьющего игрока
void CheckShooterGamepadInput(bool spinActive[4], int gamepadNumber) {
    if (IsGamepadAvailable(gamepadNumber)) {
        // Проверяем кнопки джойстика для кручения
        spinActive[0] = IsGamepadButtonDown(gamepadNumber, GAMEPAD_BUTTON_LEFT_FACE_LEFT);  // Влево
        spinActive[1] = IsGamepadButtonDown(gamepadNumber, GAMEPAD_BUTTON_LEFT_FACE_RIGHT); // Вправо
        spinActive[2] = IsGamepadButtonDown(gamepadNumber, GAMEPAD_BUTTON_LEFT_FACE_UP);    // Вверх
        spinActive[3] = IsGamepadButtonDown(gamepadNumber, GAMEPAD_BUTTON_LEFT_FACE_DOWN);  // Вниз
    }
}

// Функция для обработки удара на R2 джойстика (УМЕНЬШЕННАЯ сила)
void HandleGamepadShoot(Circle& circle, bool spinActive[4], int gamepadNumber) {
    if (IsGamepadAvailable(gamepadNumber)) {
        // Проверяем нажатие R2 (правый триггер)
        float r2Value = GetGamepadAxisMovement(gamepadNumber, GAMEPAD_AXIS_RIGHT_TRIGGER);

        // Если R2 нажат больше чем на 50%
        if (r2Value > 0.5f) {
            // Получаем направление с правого стика
            float rightX = GetGamepadAxisMovement(gamepadNumber, GAMEPAD_AXIS_RIGHT_X);
            float rightY = GetGamepadAxisMovement(gamepadNumber, GAMEPAD_AXIS_RIGHT_Y);

            Vector2 direction = { rightX, rightY };

            // Если стик не используется, направление по умолчанию - вверх
            if (Vector2Length(direction) < 0.1f) {
                direction.x = 0;
                direction.y = -1;
            }
            else {
                direction = Vector2Normalize(direction);
            }

            // УМЕНЬШЕННАЯ сила удара для джойстика
            float powerMultiplier;
            float basePower;

            if (currentGameMode == PENALTY) {
                // Для пенальти - уменьшенный удар
                powerMultiplier = 0.25f + (r2Value * 0.1f); // 0.25-0.35 (было 0.35-0.5)
                basePower = 150.0f; // Уменьшено с 180.0f
            }
            else {
                // Для свободного удара - слабый удар
                powerMultiplier = 0.15f + (r2Value * 0.08f); // 0.15-0.23 (было 0.25-0.35)
                basePower = 120.0f; // Уменьшено с 150.0f
            }

            Vector2 acceleration = Vector2Scale(direction, basePower * powerMultiplier);

            circle.velocity = acceleration;
            circle.wasShot = true; // Устанавливаем флаг, что был произведен удар

            // Применяем крученый удар если выбран тип
            bool anySpinActive = false;
            for (int i = 0; i < 4; i++) {
                if (spinActive[i]) {
                    anySpinActive = true;
                    break;
                }
            }

            if (anySpinActive) {
                ApplySpin(circle, direction, spinActive);
            }

            // В режиме пенальти после удара мяч нельзя больше перемещать
            if (currentGameMode == PENALTY) {
                circle.canMoveFreely = false;
            }
        }
    }
}

int main()
{
    InitWindow(MAX_WIDTH, MAX_HEIGHT, "2 Players Football Game");
    SetTargetFPS(60);

    // Загружаем текстуру мяча
    LoadBallTexture();

    // Состояние игры
    GameState gameState = GAME_MODE_SELECTION;

    // Кнопки выбора режима игры
    Button freeKickButton = CreateButton(MAX_WIDTH / 2 - 150, 350, 300, 50, "FREE KICK", GREEN, WHITE);
    Button penaltyButton = CreateButton(MAX_WIDTH / 2 - 150, 420, 300, 50, "PENALTY", YELLOW, WHITE);

    // Игровые объекты
    bool dragging = false;
    Circle* selectedCircle = nullptr;
    Vector2 dragStartPosition;
    int player1Score = 0, player2Score = 0; // Счет для двух игроков
    bool spinActive[4] = { false, false, false, false }; // Типы кручения: 0=влево, 1=вправо, 2=вверх, 3=вниз
    int goalkeeperController = 1; // По умолчанию игрок 1 управляет вратарем
    bool r2Pressed = false; // Флаг для отслеживания нажатия R2

    std::vector<Circle> circles;

    // Создаем ворота вверху экрана (опущены ниже)
    Goal goal = CreateGoal(200.0f, 100.0f, { MAX_WIDTH / 2.0f, 150.0f });

    // Создаем вратаря с PNG текстурой (игрок 1 управляет вратарем по умолчанию)
    Goalkeeper goalkeeper = CreateGoalkeeper(80.0f, 60.0f, { MAX_WIDTH / 2.0f, goal.position.y + 20.0f }, "goalkeeper (1).png", goalkeeperController);

    float deltaTime = 0.0f;

    while (!WindowShouldClose()) {
        deltaTime = GetFrameTime();
        Vector2 mousePosition = GetMousePosition();

        // Обновляем анимации
        UpdateAnimations(deltaTime);

        // Обработка состояний игры
        switch (gameState) {
        case GAME_MODE_SELECTION:
            if (IsButtonClicked(freeKickButton)) {
                currentGameMode = FREE_KICK;
                // Генерируем мяч в зависимости от режима
                circles.clear();
                GenerateCircles(circles, 1, 15.0f, 0, 0, currentGameMode);
                gameState = TWO_PLAYERS_GAME;
            }
            if (IsButtonClicked(penaltyButton)) {
                currentGameMode = PENALTY;
                // Генерируем мяч в зависимости от режима
                circles.clear();
                GenerateCircles(circles, 1, 15.0f, 0, 0, currentGameMode);
                gameState = TWO_PLAYERS_GAME;
            }
            break;

        case TWO_PLAYERS_GAME:
        {
            // Проверяем ввод с джойстика для бьющего игрока (игрок 2)
            CheckShooterGamepadInput(spinActive, 1);

            // Резервное управление клавиатурой для бьющего игрока
            if (!IsGamepadAvailable(1)) {
                spinActive[0] = IsKeyDown(KEY_J); // Влево
                spinActive[1] = IsKeyDown(KEY_L); // Вправо
                spinActive[2] = IsKeyDown(KEY_I); // Вверх
                spinActive[3] = IsKeyDown(KEY_K); // Вниз
            }

            // Игровая логика для игрока 2 (бьющий)
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                for (auto& circle : circles) {
                    // В режиме пенальти проверяем, можно ли перемещать мяч
                    if (currentGameMode == PENALTY && !circle.canMoveFreely) {
                        continue; // Пропускаем мяч, который нельзя перемещать
                    }

                    if (CheckCollisionPointCircle(mousePosition, circle.position, circle.radius) && circle.controllingPlayer == 1) {
                        dragging = true;
                        selectedCircle = &circle;
                        dragStartPosition = mousePosition;
                        // Сохраняем позицию удара
                        circle.hitPosition = circle.position;
                        break;
                    }
                }
            }

            // Обработка удара на R2 джойстика
            bool currentR2Pressed = false;
            if (IsGamepadAvailable(1)) {
                float r2Value = GetGamepadAxisMovement(1, GAMEPAD_AXIS_RIGHT_TRIGGER);
                currentR2Pressed = (r2Value > 0.5f);

                // Если R2 только что нажат и мяч не перетаскивается
                if (currentR2Pressed && !r2Pressed && selectedCircle == nullptr) {
                    for (auto& circle : circles) {
                        if (currentGameMode == PENALTY && !circle.canMoveFreely) {
                            continue;
                        }
                        if (circle.controllingPlayer == 1) {
                            HandleGamepadShoot(circle, spinActive, 1);
                            break;
                        }
                    }
                }
            }
            r2Pressed = currentR2Pressed;

            // Старое управление кнопкой B (для обратной совместимости) - УМЕНЬШЕННАЯ сила
            if (IsGamepadAvailable(1) && IsGamepadButtonPressed(1, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT) && selectedCircle == nullptr && !r2Pressed) {
                for (auto& circle : circles) {
                    if (currentGameMode == PENALTY && !circle.canMoveFreely) {
                        continue;
                    }
                    if (circle.controllingPlayer == 1) {
                        // Автоматический удар с УМЕНЬШЕННОЙ силой при нажатии кнопки джойстика
                        Vector2 direction = { 0, -1 }; // Удар прямо вверх
                        float powerMultiplier;
                        float basePower;

                        if (currentGameMode == PENALTY) {
                            // Для пенальти - уменьшенный удар
                            powerMultiplier = 0.22f; // Уменьшено с 0.3f
                            basePower = 150.0f; // Уменьшено с 180.0f
                        }
                        else {
                            // Для свободного удара - слабый удар
                            powerMultiplier = 0.15f; // Уменьшено с 0.2f
                            basePower = 120.0f; // Уменьшено с 150.0f
                        }

                        Vector2 acceleration = Vector2Scale(direction, basePower * powerMultiplier);
                        circle.velocity = acceleration;
                        circle.wasShot = true; // Устанавливаем флаг, что был произведен удар

                        // Применяем крученый удар если выбран тип
                        bool anySpinActive = false;
                        for (int i = 0; i < 4; i++) {
                            if (spinActive[i]) {
                                anySpinActive = true;
                                break;
                            }
                        }
                        if (anySpinActive) {
                            ApplySpin(circle, direction, spinActive);
                        }
                        break;
                    }
                }
            }

            std::vector<std::pair<Circle*, Circle*>> collisions;

            for (int i = 0; i < circles.size() - 1; ++i) {
                for (int j = i + 1; j < circles.size(); ++j) {
                    HandleCollision(collisions, circles[i], circles[j]);
                }
            }

            for (auto& collision : collisions) {
                DynamicCollisionResolution(*collision.first, *collision.second);
            }

            if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
                if (selectedCircle != nullptr) {
                    // Вычисляем направление и силу удара
                    Vector2 direction = Vector2Subtract(mousePosition, selectedCircle->position);
                    float distance = Vector2Length(direction);

                    // Ограничиваем максимальную дистанцию для контроля силы
                    float maxDistance = 150.0f;
                    if (distance > maxDistance) {
                        distance = maxDistance;
                        direction = Vector2Scale(Vector2Normalize(direction), maxDistance);
                    }

                    // УМЕНЬШЕННАЯ сила удара для джойстика
                    float powerMultiplier;
                    float basePower;

                    if (currentGameMode == PENALTY) {
                        // Для пенальти - уменьшенный удар
                        powerMultiplier = 0.22f; // Уменьшено с 0.3f
                        basePower = 150.0f; // Уменьшено с 180.0f
                    }
                    else {
                        // Для свободного удара - слабый удар
                        powerMultiplier = 0.15f; // Уменьшено с 0.2f
                        basePower = 120.0f; // Уменьшено с 150.0f
                    }

                    Vector2 acceleration = Vector2Scale(Vector2Normalize(direction), distance * powerMultiplier);

                    selectedCircle->velocity = acceleration;
                    selectedCircle->wasShot = true; // Устанавливаем флаг, что был произведен удар

                    // Применяем крученый удар если выбран тип
                    bool anySpinActive = false;
                    for (int i = 0; i < 4; i++) {
                        if (spinActive[i]) {
                            anySpinActive = true;
                            break;
                        }
                    }

                    if (anySpinActive) {
                        ApplySpin(*selectedCircle, direction, spinActive);
                    }

                    // В режиме пенальти после удара мяч нельзя больше перемещать
                    if (currentGameMode == PENALTY) {
                        selectedCircle->canMoveFreely = false;
                    }
                }
                dragging = false;
                selectedCircle = nullptr;
            }

            // Обновляем вратаря (управляется игроком 1)
            UpdateGoalkeeper(goalkeeper, deltaTime);

            for (auto& circle : circles) {
                // ОБНОВЛЯЕМ КРУЧЕНИЕ МЯЧА ПЕРЕД ОБНОВЛЕНИЕМ ПОЗИЦИИ
                UpdateSpin(circle, deltaTime);

                circle.accelerate = Vector2Scale(circle.velocity, damping);
                circle.velocity = Vector2Add(circle.velocity, circle.accelerate);
                circle.position = Vector2Add(circle.position, circle.velocity);

                // Проверяем столкновение с вратарем и получаем результат
                bool wasBlocked = HandleGoalkeeperCollision(circle, goalkeeper);

                // Если вратарь отбил мяч И мяч был ранее брошен (удар произведен), засчитываем очко первому игроку
                if (wasBlocked && circle.wasShot && !circle.wasBlockedByGoalkeeper) {
                    // Это первое столкновение после удара - засчитываем очко игроку 1 (вратарю)
                    player1Score++;
                    circle.wasBlockedByGoalkeeper = true; // Устанавливаем флаг
                    std::cout << "Goalkeeper blocked the shot! Player 1 scores! Score: " << player1Score << " - " << player2Score << std::endl;
                }

                // Проверяем вылет за границы
                if (IsCircleOutOfBounds(circle)) {
                    ResetCircle(circle, currentGameMode);
                    // При вылете мяча за границы очко получает вратарь (игрок 1)
                    player1Score++;
                    std::cout << "Ball out of bounds! Player 1 scores! Score: " << player1Score << " - " << player2Score << std::endl;
                }

                // Проверяем пересечение линии ворот (мимо ворот)
                if (CheckGoalLineCrossing(circle, goal)) {
                    ResetCircle(circle, currentGameMode);
                    // При промахе очко получает вратарь (игрок 1)
                    player1Score++;
                    std::cout << "Missed goal! Player 1 scores! Score: " << player1Score << " - " << player2Score << std::endl;
                }

                // Проверяем касание зеленой линии (гол)
                if (CheckGreenLineTouch(circle, goal)) {
                    // Гол! Очко получает бьющий (игрок 2)
                    player2Score++;
                    StartGoalAnimation(); // Запускаем анимацию гола
                    ResetCircle(circle, currentGameMode);
                    std::cout << "GOAL! Player 2 scores! Score: " << player1Score << " - " << player2Score << std::endl;
                }

                // Проверяем касание ГОРИЗОНТАЛЬНЫХ белых линий СБОКУ ОТ ШТАНГ
                if (CheckSideLinesCollision(circle, goal)) {
                    ResetToHitPosition(circle, currentGameMode);
                    // При касании боковых линий очко получает вратарь (игрок 1)
                    player1Score++;
                    std::cout << "Side lines touched! Player 1 scores! Score: " << player1Score << " - " << player2Score << std::endl;
                }

                // Обработка столкновений со стенами
                HandleWallCollision(circle);

                // Обработка столкновений с воротами (мяч отскакивает от штанг)
                HandleGoalCollision(circle, goal);

                // В режиме пенальти, если мяч почти остановился, возвращаем его на стартовую позицию
                if (currentGameMode == PENALTY && !circle.canMoveFreely && Vector2Length(circle.velocity) < 10.0f) {
                    ResetCircle(circle, currentGameMode);
                }
            }
        }
        break;
        }

        BeginDrawing();
        ClearBackground(DARKGREEN);

        switch (gameState) {
        case GAME_MODE_SELECTION:
            DrawGameModeSelection(freeKickButton, penaltyButton);
            break;

        case TWO_PLAYERS_GAME:
        {
            // Координаты для линий на уровне низа штанг
            float postBottomY = goal.position.y + goal.height / 2;
            float leftPostX = goal.position.x - goal.width / 2;
            float rightPostX = goal.position.x + goal.width / 2;

            // Рисуем зеленую линию (выше желтой на 50 пикселей) - для гола
            float greenLineY = postBottomY - 50.0f;
            DrawLine(leftPostX, greenLineY, rightPostX, greenLineY, GREEN);

            // Рисуем желтую линию на уровне низа штанг (горизонтальная)
            DrawLine(leftPostX, postBottomY, rightPostX, postBottomY, WHITE);

            // Рисуем ГОРИЗОНТАЛЬНЫЕ белые линии СБОКУ ОТ ШТАНГ (теперь прилегают к воротам)
            // Левая ГОРИЗОНТАЛЬНАя белая линия СЛЕВА от левой штанги
            DrawLine(0, postBottomY, leftPostX, postBottomY, WHITE);

            // Правая ГОРИЗОНТАЛЬНАЯ белая линия СПРАВА от правой штанги
            DrawLine(rightPostX, postBottomY, MAX_WIDTH, postBottomY, WHITE);

            // Рисуем ворота (штангИ)
            DrawGoal(goal);

            // Рисуем вратаря (PNG текстура)
            DrawGoalkeeper(goalkeeper);

            // Рисуем мячи с текстурами
            for (const auto& circle : circles) {
                DrawBall(circle);
            }

            // Рисуем стрелку направления для джойстика (если подключен и мячом управляет игрок 2)
            if (IsGamepadAvailable(1)) {
                for (const auto& circle : circles) {
                    if (circle.controllingPlayer == 1) {
                        DrawGamepadDirectionArrow(circle, spinActive, 1);
                        break;
                    }
                }
            }

            // Рисуем стрелку направления удара для мыши, если перетаскиваем мяч
            if (dragging && selectedCircle != nullptr) {
                DrawMouseDirectionArrow(*selectedCircle, mousePosition, dragging, spinActive);
            }

            // Отрисовываем анимации (поверх всего)
            DrawAnimations();

            // Отображаем режим игры
            DrawGameModeInfo(currentGameMode);

            // Отображаем счет двух игроков
            DrawTwoPlayersScore(player1Score, player2Score);

            // Отображаем управление
            DrawText("PLAYER 1 (Goalkeeper):", 10, MAX_HEIGHT - 160, 15, BLUE);
            if (IsGamepadAvailable(0)) {
                DrawText("Gamepad: Left Stick - Move, A - Jump", 10, MAX_HEIGHT - 140, 15, BLUE);
            }
            else {
                DrawText("Keyboard: Arrows - Move, RCTRL - Jump", 10, MAX_HEIGHT - 140, 15, BLUE);
            }

            DrawText("PLAYER 2 (Shooter):", 10, MAX_HEIGHT - 110, 15, RED);
            if (IsGamepadAvailable(1)) {
                DrawText("Gamepad: D-Pad - Spin, R2 - Shoot", 10, MAX_HEIGHT - 90, 15, RED);
                DrawText("Right Stick - Aim", 10, MAX_HEIGHT - 70, 15, RED);
                DrawText("Mouse: Click&Drag - Aim/Shoot", 10, MAX_HEIGHT - 50, 15, RED);
            }
            else {
                DrawText("Keyboard: J/L/I/K - Spin, Mouse - Aim/Shoot", 10, MAX_HEIGHT - 90, 15, RED);
            }

            DrawText("ESC - Exit Game", 10, MAX_HEIGHT - 30, 15, WHITE);
        }
        break;
        }

        EndDrawing();
    }

    // Освобождаем ресурсы
    if (goalkeeper.texture.id != 0) {
        UnloadTexture(goalkeeper.texture);
    }
    if (ballTexture.id != 0) {
        UnloadTexture(ballTexture);
    }

    CloseWindow();
    return 0;
}