#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <switch.h>

typedef struct {
    u64 button;
    const char* name;
    float freq;
} Note;

static const Note notes[] = {
    { HidNpadButton_Down,  "Do  (C4) - 261.6 Hz", 261.63f },
    { HidNpadButton_Right, "Re  (D4) - 293.7 Hz", 293.66f },
    { HidNpadButton_Up,    "Mi  (E4) - 329.6 Hz", 329.63f },
    { HidNpadButton_Left,  "Fa  (F4) - 349.2 Hz", 349.23f },
    { HidNpadButton_B,     "Sol (G4) - 392.0 Hz", 392.00f },
    { HidNpadButton_A,     "La  (A4) - 440.0 Hz", 440.00f },
    { HidNpadButton_Y,     "Si  (B4) - 493.9 Hz", 493.88f },
    { HidNpadButton_X,     "Do  (C5) - 523.3 Hz", 523.25f }
};

static const int NUM_NOTES = sizeof(notes) / sizeof(notes[0]);

// Набор дескрипторов для разных режимов контроллера
typedef enum {
    DEV_HANDHELD = 0,
    DEV_JOY_DUAL,
    DEV_FULL_KEY,
    DEV_JOY_LEFT,
    DEV_JOY_RIGHT,
    DEV_COUNT
} ControllerMode;

int main(void) {
    consoleInit(NULL);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    // Инициализируем вибромоторы для всех возможных режимов подключения
    HidVibrationDeviceHandle vibDevs[DEV_COUNT][2];
    memset(vibDevs, 0, sizeof(vibDevs));

    hidInitializeVibrationDevices(vibDevs[DEV_HANDHELD], 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    hidInitializeVibrationDevices(vibDevs[DEV_JOY_DUAL], 2, HidNpadIdType_No1,      HidNpadStyleTag_NpadJoyDual);
    hidInitializeVibrationDevices(vibDevs[DEV_FULL_KEY], 1, HidNpadIdType_No1,      HidNpadStyleTag_NpadFullKey);
    hidInitializeVibrationDevices(vibDevs[DEV_JOY_LEFT], 1, HidNpadIdType_No1,      HidNpadStyleTag_NpadJoyLeft);
    hidInitializeVibrationDevices(vibDevs[DEV_JOY_RIGHT],1, HidNpadIdType_No1,      HidNpadStyleTag_NpadJoyRight);

    HidVibrationValue vibValues[2];
    memset(vibValues, 0, sizeof(vibValues));

    printf("\x1b[2;2H=== Joy-Con HD Rumble Piano v1.1 ===");
    printf("\x1b[4;2HControls:");
    printf("\x1b[6;4HD-Pad Down  -> Do  (C4)");
    printf("\x1b[7;4HD-Pad Right -> Re  (D4)");
    printf("\x1b[8;4HD-Pad Up    -> Mi  (E4)");
    printf("\x1b[9;4HD-Pad Left  -> Fa  (F4)");
    printf("\x1b[10;4HButton B    -> Sol (G4)");
    printf("\x1b[11;4HButton A    -> La  (A4)");
    printf("\x1b[12;4HButton Y    -> Si  (B4)");
    printf("\x1b[13;4HButton X    -> Do  (C5)");
    printf("\x1b[17;2HPress [+] to exit.");

    int activeNoteIdx = -1;
    float lastFreq = -1.0f;
    ControllerMode lastMode = DEV_COUNT;

    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 kHeld = padGetButtons(&pad);
        u64 kDown = padGetButtonsDown(&pad);

        if (kDown & HidNpadButton_Plus) break;

        // 1. Если нажата новая кнопка ноты — запоминаем её как приоритетную
        for (int i = 0; i < NUM_NOTES; i++) {
            if (kDown & notes[i].button) {
                activeNoteIdx = i;
                break;
            }
        }

        // 2. Если приоритетная кнопка отпущена — ищем другую зажатую кнопку
        if (activeNoteIdx != -1 && !(kHeld & notes[activeNoteIdx].button)) {
            activeNoteIdx = -1;
            for (int i = 0; i < NUM_NOTES; i++) {
                if (kHeld & notes[i].button) {
                    activeNoteIdx = i;
                    break;
                }
            }
        }

        float currentFreq = (activeNoteIdx != -1) ? notes[activeNoteIdx].freq : 0.0f;
        const char* currentName = (activeNoteIdx != -1) ? notes[activeNoteIdx].name : "Silence             ";

        // 3. Определяем текущий подключенный контроллер и количество моторов
        u32 style = padGetStyleSet(&pad);
        ControllerMode currentMode = DEV_HANDHELD;
        int motorCount = 2;

        if (style & HidNpadStyleTag_NpadHandheld) {
            currentMode = DEV_HANDHELD;
            motorCount = 2;
        } else if (style & HidNpadStyleTag_NpadJoyDual) {
            currentMode = DEV_JOY_DUAL;
            motorCount = 2;
        } else if (style & HidNpadStyleTag_NpadFullKey) {
            currentMode = DEV_FULL_KEY;
            motorCount = 1;
        } else if (style & HidNpadStyleTag_NpadJoyLeft) {
            currentMode = DEV_JOY_LEFT;
            motorCount = 1;
        } else if (style & HidNpadStyleTag_NpadJoyRight) {
            currentMode = DEV_JOY_RIGHT;
            motorCount = 1;
        }

        // 4. Отправляем сигнал только если изменилась частота или тип контроллера
        if (currentFreq != lastFreq || currentMode != lastMode) {
            // Если сменился контроллер во время игры — глушим старый
            if (lastMode != DEV_COUNT && lastMode != currentMode) {
                memset(vibValues, 0, sizeof(vibValues));
                hidSendVibrationValues(vibDevs[lastMode], vibValues, 2);
            }

            for (int i = 0; i < motorCount; i++) {
                if (currentFreq > 0.0f) {
                    vibValues[i].amp_low   = 0.0f;
                    vibValues[i].freq_low  = 160.0f;
                    vibValues[i].amp_high  = 0.65f;
                    vibValues[i].freq_high = currentFreq;
                } else {
                    vibValues[i].amp_low   = 0.0f;
                    vibValues[i].freq_low  = 160.0f;
                    vibValues[i].amp_high  = 0.0f;
                    vibValues[i].freq_high = 320.0f;
                }
            }

            hidSendVibrationValues(vibDevs[currentMode], vibValues, motorCount);

            printf("\x1b[15;2HPlaying: \x1b[32m%s\x1b[0m", currentName);
            lastFreq = currentFreq;
            lastMode = currentMode;
        }

        consoleUpdate(NULL);
    }

    // Останавливаем все вибромоторы перед выходом
    memset(vibValues, 0, sizeof(vibValues));
    for (int m = 0; m < DEV_COUNT; m++) {
        hidSendVibrationValues(vibDevs[m], vibValues, 2);
    }

    consoleExit(NULL);
    return 0;
}

