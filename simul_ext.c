/* Proyecto Sistemas Operativos 2026-2027
   Simulador de un sistema de ficheros ext simplificado
   Gonzalo Caro y Hugo Catalán */

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "cabeceras.h"

#define LONGITUD_COMANDO 100

int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2);
void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich);
void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich);
void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich);
void GrabarDatos(EXT_DATOS *memdatos, FILE *fich);

int main()
{
    char comando[LONGITUD_COMANDO];
    char orden[LONGITUD_COMANDO];
    char argumento1[LONGITUD_COMANDO];
    char argumento2[LONGITUD_COMANDO];

    EXT_SIMPLE_SUPERBLOCK ext_superblock;
    EXT_BYTE_MAPS ext_bytemaps;
    EXT_BLQ_INODOS ext_blq_inodos;
    EXT_ENTRADA_DIR directorio[MAX_FICHEROS];
    EXT_DATOS memdatos[MAX_BLOQUES_DATOS];
    EXT_DATOS datosfich[MAX_BLOQUES_PARTICION];
    FILE *fent;

    // Lectura del fichero completo de una sola vez
    fent = fopen("particion.bin", "r+b");
    if (fent == NULL) {
        printf("ERROR: No se puede abrir particion.bin\n");
        return 1;
    }
    if (fread(datosfich, SIZE_BLOQUE, MAX_BLOQUES_PARTICION, fent) != MAX_BLOQUES_PARTICION) {
        printf("ERROR: No se ha podido leer particion.bin completo\n");
        fclose(fent);
        return 1;
    }

    // Bloque 0 superbloque, 1 bytemaps, 2 inodos, 3 directorio, del 4 en adelante datos
    memcpy(&ext_superblock, &datosfich[0], SIZE_BLOQUE);
    memcpy(&ext_bytemaps, &datosfich[1], SIZE_BLOQUE);
    memcpy(&ext_blq_inodos, &datosfich[2], SIZE_BLOQUE);
    // el directorio ocupa 400 bytes, si se copian 512 nos salimos del array
    memcpy(directorio, &datosfich[3], sizeof(directorio));
    memcpy(memdatos, &datosfich[PRIM_BLOQUE_DATOS], MAX_BLOQUES_DATOS * SIZE_BLOQUE);

    // Bucle de tratamiento de comandos
    for (;;) {
        do {
            printf(">> ");
            fflush(stdout);
            // si se acaba la entrada (Ctrl+D) salimos igual que con salir
            if (fgets(comando, LONGITUD_COMANDO, stdin) == NULL)
                strcpy(comando, "salir");
        } while (ComprobarComando(comando, orden, argumento1, argumento2) != 0);

        // Con salir se graba todo y se cierra el fichero
        if (strcmp(orden, "salir") == 0) {
            Grabarinodosydirectorio(directorio, &ext_blq_inodos, fent);
            GrabarByteMaps(&ext_bytemaps, fent);
            GrabarSuperBloque(&ext_superblock, fent);
            GrabarDatos(memdatos, fent);
            fclose(fent);
            return 0;
        }
    }
}

/* Separa la línea en orden y argumentos. Devuelve 0 si el comando es correcto */
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2)
{
    int i, leidos, necesarios;

    leidos = sscanf(strcomando, "%s %s %s", orden, argumento1, argumento2);
    if (leidos <= 0)    // línea en blanco
        return 1;

    // En el ejemplo del enunciado se usa "Copy", así que pasamos la orden a minúsculas
    for (i = 0; orden[i] != '\0'; i++)
        orden[i] = tolower((unsigned char)orden[i]);

    if (strcmp(orden, "salir") == 0)
        necesarios = 1;
    else {
        printf("ERROR: Comando ilegal [salir]\n");
        return 1;
    }

    if (leidos < necesarios) {
        printf("ERROR: Faltan argumentos para %s\n", orden);
        return 1;
    }
    return 0;
}

/* Funciones de grabación: cada una se coloca en su bloque y escribe */
void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich)
{
    fseek(fich, 2 * SIZE_BLOQUE, SEEK_SET);
    fwrite(inodos, SIZE_BLOQUE, 1, fich);
    // el directorio va justo después, en el bloque 3
    fwrite(directorio, sizeof(EXT_ENTRADA_DIR), MAX_FICHEROS, fich);
}

void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich)
{
    fseek(fich, SIZE_BLOQUE, SEEK_SET);
    fwrite(ext_bytemaps, SIZE_BLOQUE, 1, fich);
}

void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich)
{
    fseek(fich, 0, SEEK_SET);
    fwrite(ext_superblock, SIZE_BLOQUE, 1, fich);
}

void GrabarDatos(EXT_DATOS *memdatos, FILE *fich)
{
    fseek(fich, PRIM_BLOQUE_DATOS * SIZE_BLOQUE, SEEK_SET);
    fwrite(memdatos, SIZE_BLOQUE, MAX_BLOQUES_DATOS, fich);
}
