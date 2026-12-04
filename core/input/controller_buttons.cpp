#include "controller_buttons.h"

static const ControllerButton buttons[] = {{1, 0, "controller.button.a", "A"},
                                           {2, 1, "controller.button.b", "B"},
                                           {3, 2, "controller.button.x", "X"},
                                           {4, 3, "controller.button.y", "Y"},
                                           {5, 6, "controller.button.up", "D-pad Up"},
                                           {6, 7, "controller.button.down", "D-pad Down"},
                                           {7, 4, "controller.button.left", "D-pad Left"},
                                           {8, 5, "controller.button.right", "D-pad Right"},
                                           {9, 13, "controller.button.select", "SELECT"},
                                           {11, 10, "controller.button.zl", "ZL"},
                                           {12, 11, "controller.button.zr", "ZR"},
                                           {14, 12, "controller.button.start", "START"},
                                           {-100, 8, "controller.button.l", "L"},
                                           {-99, 9, "controller.button.r", "R"}};

const ControllerButton *controller_button(int key) {
    for (unsigned i = 0; i < sizeof(buttons) / sizeof(buttons[0]); i++) {
        if (buttons[i].key == key) {
            return &buttons[i];
        }
    }
    return nullptr;
}
