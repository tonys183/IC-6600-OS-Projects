#include <stdio.h>
#include "config/config.h"
#include "menu/gui/menu_gui.h"

int main(void) {
    Config config;
    leerConfig("config/config.txt", &config);
    menu_gui(&config);
    return 0;
}
