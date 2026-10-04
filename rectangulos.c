#include <stdio.h>
#include <stdlib.h>
#include "structs/pair.h"
#include "depurador/depurador.h"
#include "tools/hs.h"

int main(int argc, char *argv[]) {
    if (ordenar_externo(argv[1], "pene.bin", atoi(argv[2])) == -1) {
        printf("Error al ordenar\n");
        return 1;
    }
    
    return 0;
}
