/* Proyecto Sistemas Operativos 2026-2027
   Simulador de un sistema de ficheros ext simplificado
   Gonzalo Caro y Hugo Catalán */

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "cabeceras.h"

#define LONGITUD_COMANDO 100

void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps);
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2);
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup);
int BuscaFich(EXT_ENTRADA_DIR *directorio, char *nombre);
int NombreValido(EXT_ENTRADA_DIR *directorio, char *nombre);
void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos);
int Renombrar(EXT_ENTRADA_DIR *directorio, char *nombreantiguo, char *nombrenuevo);
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
             EXT_DATOS *memdatos, char *nombre);
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           char *nombre);
int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino);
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
    int error;
    int grabardatos = 0;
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

        // Estos comandos no modifican nada, no hace falta grabar
        if (strcmp(orden, "info") == 0) {
            LeeSuperBloque(&ext_superblock);
            continue;
        }
        if (strcmp(orden, "bytemaps") == 0) {
            Printbytemaps(&ext_bytemaps);
            continue;
        }
        if (strcmp(orden, "dir") == 0) {
            Directorio(directorio, &ext_blq_inodos);
            continue;
        }
        if (strcmp(orden, "imprimir") == 0) {
            Imprimir(directorio, &ext_blq_inodos, memdatos, argumento1);
            continue;
        }

        error = 0;
        if (strcmp(orden, "rename") == 0)
            error = Renombrar(directorio, argumento1, argumento2);
        if (strcmp(orden, "remove") == 0)
            error = Borrar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock,
                           argumento1);
        if (strcmp(orden, "copy") == 0) {
            error = Copiar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock,
                           memdatos, argumento1, argumento2);
            grabardatos = 1;
        }

        // Escritura de metadatos en comandos rename, remove, copy
        if (error == 0) {
            Grabarinodosydirectorio(directorio, &ext_blq_inodos, fent);
            GrabarByteMaps(&ext_bytemaps, fent);
            GrabarSuperBloque(&ext_superblock, fent);
            if (grabardatos)
                GrabarDatos(memdatos, fent);
            fflush(fent);
        }
        grabardatos = 0;

        // Con salir ya se han escrito los metadatos, faltan los datos y cerrar
        if (strcmp(orden, "salir") == 0) {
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

    if (strcmp(orden, "info") == 0 || strcmp(orden, "bytemaps") == 0 ||
        strcmp(orden, "dir") == 0 || strcmp(orden, "salir") == 0)
        necesarios = 1;
    else if (strcmp(orden, "imprimir") == 0 || strcmp(orden, "remove") == 0)
        necesarios = 2;
    else if (strcmp(orden, "rename") == 0 || strcmp(orden, "copy") == 0)
        necesarios = 3;
    else {
        printf("ERROR: Comando ilegal [bytemaps,copy,dir,info,imprimir,rename,remove,salir]\n");
        return 1;
    }

    if (leidos < necesarios) {
        printf("ERROR: Faltan argumentos para %s\n", orden);
        return 1;
    }
    return 0;
}

/* Comando info */
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup)
{
    printf("Bloque %u Bytes\n", psup->s_block_size);
    printf("inodos particion = %u\n", psup->s_inodes_count);
    printf("inodos libres = %u\n", psup->s_free_inodes_count);
    printf("Bloques particion = %u\n", psup->s_blocks_count);
    printf("Bloques libres = %u\n", psup->s_free_blocks_count);
    printf("Primer bloque de datos = %u\n", psup->s_first_data_block);
}

/* Comando bytemaps: todos los inodos y los 25 primeros bloques */
void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps)
{
    int i;

    printf("Inodos :");
    for (i = 0; i < MAX_INODOS; i++)
        printf("%d ", ext_bytemaps->bmap_inodos[i]);
    printf("\nBloques [0-25] :");
    for (i = 0; i < 25; i++)
        printf("%d ", ext_bytemaps->bmap_bloques[i]);
    printf("\n");
}

/* Devuelve la posición del fichero en el directorio o -1 si no está.
   Empieza en 1 porque la entrada 0 es el propio directorio */
int BuscaFich(EXT_ENTRADA_DIR *directorio, char *nombre)
{
    int i;

    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo != NULL_INODO &&
            strcmp(directorio[i].dir_nfich, nombre) == 0)
            return i;
    }
    return -1;
}

/* Comprueba que un nombre se puede usar para un fichero nuevo (rename y copy) */
int NombreValido(EXT_ENTRADA_DIR *directorio, char *nombre)
{
    if (BuscaFich(directorio, nombre) != -1 || strcmp(nombre, ".") == 0) {
        printf("ERROR: El fichero %s ya existe\n", nombre);
        return 0;
    }
    if (strlen(nombre) >= LEN_NFICH) {
        printf("ERROR: El nombre no puede tener mas de %d caracteres\n", LEN_NFICH - 1);
        return 0;
    }
    return 1;
}

/* Comando dir */
void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos)
{
    int i, j;
    EXT_SIMPLE_INODE *inodo;

    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo == NULL_INODO)
            continue;
        inodo = &inodos->blq_inodos[directorio[i].dir_inodo];
        printf("%-15s tamaño:%-9u inodo:%d bloques:", directorio[i].dir_nfich,
               inodo->size_fichero, directorio[i].dir_inodo);
        for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++)
            if (inodo->i_nbloque[j] != NULL_BLOQUE)
                printf(" %d", inodo->i_nbloque[j]);
        printf("\n");
    }
}

/* Comando rename: solo cambia el nombre en el directorio */
int Renombrar(EXT_ENTRADA_DIR *directorio, char *nombreantiguo, char *nombrenuevo)
{
    int pos = BuscaFich(directorio, nombreantiguo);

    if (pos == -1) {
        printf("ERROR: Fichero %s no encontrado\n", nombreantiguo);
        return -1;
    }
    if (!NombreValido(directorio, nombrenuevo))
        return -1;

    strcpy(directorio[pos].dir_nfich, nombrenuevo);
    return 0;
}

/* Comando imprimir: junta los bloques en el orden del inodo y los muestra */
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
             EXT_DATOS *memdatos, char *nombre)
{
    char texto[MAX_NUMS_BLOQUE_INODO * SIZE_BLOQUE + 1];
    EXT_SIMPLE_INODE *inodo;
    int i;
    int pos = BuscaFich(directorio, nombre);

    if (pos == -1) {
        printf("ERROR: Fichero %s no encontrado\n", nombre);
        return -1;
    }
    inodo = &inodos->blq_inodos[directorio[pos].dir_inodo];

    // memdatos[0] es el bloque 4 de la partición, por eso se resta PRIM_BLOQUE_DATOS
    for (i = 0; i < MAX_NUMS_BLOQUE_INODO && inodo->i_nbloque[i] != NULL_BLOQUE; i++)
        memcpy(&texto[i * SIZE_BLOQUE], &memdatos[inodo->i_nbloque[i] - PRIM_BLOQUE_DATOS],
               SIZE_BLOQUE);

    // El último bloque no suele estar lleno, el texto acaba en size_fichero
    texto[inodo->size_fichero] = '\0';
    puts(texto);
    return 0;
}

/* Comando remove: libera bloques, inodo y entrada. El contenido no se borra */
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           char *nombre)
{
    EXT_SIMPLE_INODE *inodo;
    int i, ninodo;
    int pos = BuscaFich(directorio, nombre);

    if (pos == -1) {
        printf("ERROR: Fichero %s no encontrado\n", nombre);
        return -1;
    }
    ninodo = directorio[pos].dir_inodo;
    inodo = &inodos->blq_inodos[ninodo];

    for (i = 0; i < MAX_NUMS_BLOQUE_INODO; i++) {
        if (inodo->i_nbloque[i] != NULL_BLOQUE) {
            ext_bytemaps->bmap_bloques[inodo->i_nbloque[i]] = 0;
            ext_superblock->s_free_blocks_count++;
            inodo->i_nbloque[i] = NULL_BLOQUE;
        }
    }

    inodo->size_fichero = 0;
    ext_bytemaps->bmap_inodos[ninodo] = 0;
    ext_superblock->s_free_inodes_count++;

    strcpy(directorio[pos].dir_nfich, "");
    directorio[pos].dir_inodo = NULL_INODO;
    return 0;
}

/* Comando copy */
int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino)
{
    EXT_SIMPLE_INODE *origen, *destino;
    int i, entrada, ninodo, nbloque;
    unsigned int nbloques = 0;
    int pos = BuscaFich(directorio, nombreorigen);

    if (pos == -1) {
        printf("ERROR: Fichero %s no encontrado\n", nombreorigen);
        return -1;
    }
    if (!NombreValido(directorio, nombredestino))
        return -1;

    // Primera entrada vacía del directorio y primer inodo libre
    entrada = 1;
    while (entrada < MAX_FICHEROS && directorio[entrada].dir_inodo != NULL_INODO)
        entrada++;
    ninodo = 0;
    while (ninodo < MAX_INODOS && ext_bytemaps->bmap_inodos[ninodo] != 0)
        ninodo++;
    if (entrada == MAX_FICHEROS || ninodo == MAX_INODOS) {
        printf("ERROR: No caben mas ficheros\n");
        return -1;
    }

    origen = &inodos->blq_inodos[directorio[pos].dir_inodo];
    destino = &inodos->blq_inodos[ninodo];

    // Miramos si hay sitio antes de empezar para no dejar una copia a medias
    for (i = 0; i < MAX_NUMS_BLOQUE_INODO; i++)
        if (origen->i_nbloque[i] != NULL_BLOQUE)
            nbloques++;
    if (nbloques > ext_superblock->s_free_blocks_count) {
        printf("ERROR: No hay bloques libres suficientes\n");
        return -1;
    }

    ext_bytemaps->bmap_inodos[ninodo] = 1;
    ext_superblock->s_free_inodes_count--;
    destino->size_fichero = origen->size_fichero;

    nbloque = PRIM_BLOQUE_DATOS;
    for (i = 0; i < MAX_NUMS_BLOQUE_INODO; i++) {
        if (origen->i_nbloque[i] == NULL_BLOQUE) {
            destino->i_nbloque[i] = NULL_BLOQUE;
            continue;
        }
        // Los bloques anteriores a nbloque ya están ocupados, seguimos desde ahí
        while (ext_bytemaps->bmap_bloques[nbloque] != 0)
            nbloque++;
        memcpy(&memdatos[nbloque - PRIM_BLOQUE_DATOS],
               &memdatos[origen->i_nbloque[i] - PRIM_BLOQUE_DATOS], SIZE_BLOQUE);
        ext_bytemaps->bmap_bloques[nbloque] = 1;
        ext_superblock->s_free_blocks_count--;
        destino->i_nbloque[i] = nbloque;
    }

    strcpy(directorio[entrada].dir_nfich, nombredestino);
    directorio[entrada].dir_inodo = ninodo;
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
