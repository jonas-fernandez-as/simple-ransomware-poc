// decrypt_corrected.c - HERRAMIENTA DE DESCIFRADO PARA CBC (Compatibilidad con tu ransomware)
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>
#include <ftw.h>
#include <openssl/evp.h>
#include <openssl/err.h>
#include <limits.h>

#define MAX_PATH_LEN 4096
#define KEY_HEX_LEN 64
#define AES_KEY_SIZE 32
#define CBC_IV_SIZE 16
#define METADATA_SIZE 16  // 2 longs = 16 bytes

// Variables globales para el contexto
static unsigned char global_aesKey[32];
static int global_files_found = 0;
static int global_files_decrypted = 0;
static int global_files_failed = 0;
static int global_remove_encrypted = 1;
static int global_verbose = 0;

// Función para convertir hexadecimal a bytes
int hex_to_bytes(const char *hex, unsigned char *bytes, size_t bytes_len) {
    if (strlen(hex) != bytes_len * 2) {
        fprintf(stderr, "Error: Longitud de clave incorrecta\n");
        return 0;
    }
    
    for(size_t i = 0; i < bytes_len; i++) {
        if(sscanf(hex + 2*i, "%2hhx", &bytes[i]) != 1) {
            fprintf(stderr, "Error: Carácter hexadecimal inválido\n");
            return 0;
        }
    }
    return 1;
}

// Función para mostrar errores de OpenSSL
void handle_openssl_error() {
    unsigned long err_code;
    while((err_code = ERR_get_error())) {
        char *err_str = ERR_error_string(err_code, NULL);
        fprintf(stderr, "    [-] OpenSSL Error: %s\n", err_str);
    }
}

// Función principal de descifrado CBC (compatible con tu ransomware)
int decrypt_single_file(const char *encrypted_path) {
    if(global_verbose) {
        printf("    [*] Procesando: %s\n", encrypted_path);
    }
    
    // 1. Verificar extensión .encrypted
    if(strstr(encrypted_path, ".encrypted") == NULL) {
        if(global_verbose) {
            printf("    [-] Error: Archivo no tiene extensión .encrypted\n");
        }
        return 0;
    }
    
    // 2. Crear nombre del archivo de salida
    char original_path[MAX_PATH_LEN];
    strncpy(original_path, encrypted_path, MAX_PATH_LEN - 1);
    original_path[MAX_PATH_LEN - 1] = '\0';
    
    // Quitar .encrypted
    char *ext = strstr(original_path, ".encrypted");
    if(!ext) {
        if(global_verbose) {
            printf("    [-] Error: No se pudo encontrar extensión .encrypted\n");
        }
        return 0;
    }
    *ext = '\0'; // Cortar en la extensión
    
    // 3. Verificar que el archivo cifrado exista
    if(access(encrypted_path, F_OK) != 0) {
        if(global_verbose) {
            printf("    [-] Error: Archivo cifrado no existe o no se puede acceder\n");
        }
        return 0;
    }
    
    // 4. Abrir archivo cifrado
    FILE *in = fopen(encrypted_path, "rb");
    if(!in) {
        if(global_verbose) {
            printf("    [-] Error: No se pudo abrir archivo cifrado (%s)\n", strerror(errno));
        }
        return 0;
    }
    
    // 5. Obtener tamaño
    fseek(in, 0, SEEK_END);
    long file_size = ftell(in);
    fseek(in, 0, SEEK_SET);
    
    // El archivo debe tener al menos: IV(16) + metadata(16)
    if(file_size < CBC_IV_SIZE + METADATA_SIZE) {
        if(global_verbose) {
            printf("    [-] Error: Archivo demasiado pequeño (%ld bytes)\n", file_size);
        }
        fclose(in);
        return 0;
    }
    
    // 6. LEER EN EL FORMATO CORRECTO (como lo escribe tu ransomware)
    // Estructura en tu ransomware: [IV (16 bytes)][metadata (2 longs = 16 bytes)][ciphertext]
    
    // Leer IV (16 bytes)
    unsigned char iv[CBC_IV_SIZE];
    if(fread(iv, 1, CBC_IV_SIZE, in) != CBC_IV_SIZE) {
        if(global_verbose) {
            printf("    [-] Error leyendo IV\n");
        }
        fclose(in);
        return 0;
    }
    
    // Leer metadata (2 longs = 16 bytes)
    long original_file_size = 0;
    long is_partial_encryption = 0;
    
    if(fread(&original_file_size, sizeof(long), 1, in) != 1) {
        if(global_verbose) {
            printf("    [-] Error leyendo metadata (tamaño original)\n");
        }
        fclose(in);
        return 0;
    }
    
    if(fread(&is_partial_encryption, sizeof(long), 1, in) != 1) {
        if(global_verbose) {
            printf("    [-] Error leyendo metadata (tipo cifrado)\n");
        }
        fclose(in);
        return 0;
    }
    
    // El resto es ciphertext
    long ciphertext_len = file_size - (CBC_IV_SIZE + METADATA_SIZE);
    unsigned char *ciphertext = malloc(ciphertext_len);
    if(!ciphertext) {
        if(global_verbose) {
            printf("    [-] Error: Memoria insuficiente\n");
        }
        fclose(in);
        return 0;
    }
    
    // Leer ciphertext
    size_t read_bytes = fread(ciphertext, 1, ciphertext_len, in);
    if(read_bytes != (size_t)ciphertext_len) {
        if(global_verbose) {
            printf("    [-] Error leyendo datos cifrados\n");
        }
        free(ciphertext);
        fclose(in);
        return 0;
    }
    fclose(in);
    
    // Mostrar información del archivo
    if(global_verbose) {
        printf("        Tamaño original: %ld bytes\n", original_file_size);
        printf("        Cifrado parcial: %s\n", is_partial_encryption ? "Sí" : "No");
        printf("        Tamaño cifrado:  %ld bytes\n", ciphertext_len);
        
        // Mostrar primeros bytes del IV (para debugging)
        printf("        IV (hex): ");
        for(int i = 0; i < 8 && i < CBC_IV_SIZE; i++) {
            printf("%02x", iv[i]);
        }
        printf("...\n");
    }
    
    // 7. Configurar descifrado AES-256-CBC (¡CORRECTO para tu ransomware!)
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if(!ctx) {
        if(global_verbose) {
            printf("    [-] Error creando contexto de cifrado\n");
        }
        free(ciphertext);
        return 0;
    }
    
    // Buffer para texto plano (con espacio extra para padding)
    unsigned char *plaintext = malloc(ciphertext_len + EVP_MAX_BLOCK_LENGTH);
    if(!plaintext) {
        if(global_verbose) {
            printf("    [-] Error: Memoria insuficiente para buffer de salida\n");
        }
        free(ciphertext);
        EVP_CIPHER_CTX_free(ctx);
        return 0;
    }
    
    int plaintext_len = 0;
    int final_len = 0;
    
    // 8. Inicializar descifrado CBC (¡ESTE ES EL MODO CORRECTO!)
    if(EVP_DecryptInit_ex(ctx, EVP_aes_256_cbc(), NULL, global_aesKey, iv) != 1) {
        if(global_verbose) {
            printf("    [-] Error inicializando cifrado CBC\n");
            handle_openssl_error();
        }
        goto cleanup;
    }
    
    // 9. Descifrar datos
    if(EVP_DecryptUpdate(ctx, plaintext, &plaintext_len, ciphertext, ciphertext_len) != 1) {
        if(global_verbose) {
            printf("    [-] Error en descifrado\n");
            handle_openssl_error();
        }
        goto cleanup;
    }
    
    // 10. Finalizar descifrado (quita padding PKCS#7)
    if(EVP_DecryptFinal_ex(ctx, plaintext + plaintext_len, &final_len) != 1) {
        if(global_verbose) {
            printf("    [-] ERROR: Falló descifrado final (clave incorrecta o archivo corrupto)\n");
            handle_openssl_error();
        }
        goto cleanup;
    }
    
    plaintext_len += final_len;
    
    // 11. Verificar tamaño (para archivos parcialmente cifrados)
    if(is_partial_encryption) {
        if(global_verbose) {
            printf("        [!] Archivo cifrado parcialmente. Solo %d de %ld bytes descifrados\n", 
                   plaintext_len, original_file_size);
        }
        // Para archivos parcialmente cifrados, el tamaño descifrado será menor
    } else {
        // Para archivos completamente cifrados, deberían coincidir los tamaños
        if(plaintext_len != original_file_size && global_verbose) {
            printf("        [!] Advertencia: Tamaño descifrado (%d) != tamaño original (%ld)\n", 
                   plaintext_len, original_file_size);
        }
    }
    
    // 12. Escribir archivo descifrado
    FILE *out = fopen(original_path, "wb");
    if(!out) {
        // Intentar crear directorios si no existen
        char parent_dir[MAX_PATH_LEN];
        strncpy(parent_dir, original_path, MAX_PATH_LEN);
        char *last_slash = strrchr(parent_dir, '/');
        if(last_slash) {
            *last_slash = '\0';
            char cmd[MAX_PATH_LEN * 2];
            snprintf(cmd, sizeof(cmd), "mkdir -p \"%s\"", parent_dir);
            system(cmd);
            
            out = fopen(original_path, "wb");
        }
        
        if(!out) {
            if(global_verbose) {
                printf("    [-] Error al crear archivo descifrado: %s\n", strerror(errno));
            }
            goto cleanup;
        }
    }
    
    fwrite(plaintext, 1, plaintext_len, out);
    fclose(out);
    
    // 13. Restaurar permisos (644 para archivos regulares)
    chmod(original_path, 0644);
    
    // 14. Eliminar archivo cifrado si se solicita
    if(global_remove_encrypted) {
        if(unlink(encrypted_path) != 0 && global_verbose) {
            printf("    [!] Advertencia: No se pudo eliminar archivo cifrado\n");
        }
    }
    
    if(global_verbose) {
        printf("    [+] OK - Archivo recuperado: %s\n", original_path);
    }
    
cleanup:
    EVP_CIPHER_CTX_free(ctx);
    free(ciphertext);
    free(plaintext);
    
    return 1; // Éxito
}

// Función callback para nftw (recorrido recursivo)
static int process_entry(const char *fpath, const struct stat *sb, int typeflag, struct FTW *ftwbuf) {
    (void)sb;
    (void)ftwbuf;
    
    // Solo procesar archivos regulares
    if(typeflag != FTW_F) {
        return 0;
    }
    
    // Verificar si es archivo .encrypted
    const char *ext = strstr(fpath, ".encrypted");
    if(ext != NULL && strlen(ext) == 10) {
        global_files_found++;
        
        if(global_verbose) {
            printf("    [%d] Encontrado: %s\n", global_files_found, fpath);
        } else if(global_files_found % 100 == 0) {
            printf("    [.] Procesados %d archivos...\n", global_files_found);
        }
        
        if(decrypt_single_file(fpath)) {
            global_files_decrypted++;
        } else {
            global_files_failed++;
            if(global_verbose) {
                printf("    [-] Falló: %s\n", fpath);
            }
        }
    }
    
    return 0;
}

// Función para descifrar recursivamente desde un directorio
void decrypt_directory_recursive(const char *dirpath) {
    printf("\n[*] Explorando recursivamente: %s\n", dirpath);
    
    // Usar nftw para recorrido recursivo
    int flags = FTW_PHYS | FTW_DEPTH;
    int nopenfd = 20;
    
    if(nftw(dirpath, process_entry, nopenfd, flags) != 0) {
        printf("[-] Error al explorar directorio: %s\n", strerror(errno));
    }
}

// Función para mostrar ayuda
void print_help(const char *program_name) {
    printf("\nUso: %s <CLAVE_AES_HEX> <DIRECTORIO_RAIZ> [OPCIONES]\n\n", program_name);
    printf("Opciones:\n");
    printf("  -k       Mantener archivos .encrypted después de descifrar\n");
    printf("  -v       Mostrar información detallada durante el proceso\n");
    printf("  -h       Mostrar esta ayuda\n\n");
    printf("Ejemplos:\n");
    printf("  %s 1d7e4e90602dac529ab0a853aa5480a38c484c704353bfa2389eb8627f9f4412 /home/usuario\n", program_name);
    printf("  %s 1d7e4e90602dac529ab0a853aa5480a38c484c704353bfa2389eb8627f9f4412 /home/usuario -v\n", program_name);
    printf("  %s 1d7e4e90602dac529ab0a853aa5480a38c484c704353bfa2389eb8627f9f4412 /home/usuario -k\n", program_name);
    printf("\nNota: La clave debe tener 64 caracteres hexadecimales (32 bytes)\n");
}

// Función principal
int main(int argc, char *argv[]) {
    printf("\n═══════════════════════════════════════════════════════════\n");
    printf("   HERRAMIENTA DE DESCIFRADO CBC - Compatible con tu ransomware\n");
    printf("         (PARA FINES EDUCATIVOS ÚNICAMENTE)\n");
    printf("═══════════════════════════════════════════════════════════\n");
    
    // Procesar argumentos simples
    char *keyHex = NULL;
    char *root_directory = NULL;
    
    for(int i = 1; i < argc; i++) {
        if(argv[i][0] == '-') {
            if(strcmp(argv[i], "-k") == 0) {
                global_remove_encrypted = 0;
            } else if(strcmp(argv[i], "-v") == 0) {
                global_verbose = 1;
            } else if(strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
                print_help(argv[0]);
                return 0;
            }
        } else {
            if(keyHex == NULL) {
                keyHex = argv[i];
            } else if(root_directory == NULL) {
                root_directory = argv[i];
            }
        }
    }
    
    // Verificar argumentos requeridos
    if(keyHex == NULL || root_directory == NULL) {
        printf("\n[!] ERROR: Faltan argumentos requeridos\n");
        print_help(argv[0]);
        return 1;
    }
    
    // Verificar longitud de la clave (64 caracteres para 32 bytes)
    if(strlen(keyHex) != KEY_HEX_LEN) {
        printf("\n[!] ERROR: La clave debe tener exactamente 64 caracteres hexadecimales\n");
        printf("    Longitud recibida: %lu caracteres\n", strlen(keyHex));
        printf("    Ejemplo de clave válida: %s\n", keyHex);
        return 1;
    }
    
    // Convertir clave hexadecimal a bytes
    if(!hex_to_bytes(keyHex, global_aesKey, AES_KEY_SIZE)) {
        printf("\n[!] ERROR: La clave contiene caracteres hexadecimales no válidos\n");
        printf("    Solo se permiten: 0-9, a-f, A-F\n");
        printf("    Tu clave: %s\n", keyHex);
        return 1;
    }
    
    // Verificar que el directorio exista
    if(access(root_directory, F_OK) != 0) {
        printf("\n[!] ERROR: El directorio no existe: %s\n", root_directory);
        printf("    Error: %s\n", strerror(errno));
        return 1;
    }
    
    // Mostrar información de depuración
    printf("\n[+] Configuración:\n");
    printf("    Directorio raíz:  %s\n", root_directory);
    printf("    Clave AES:        %s\n", keyHex);
    printf("    Modo de cifrado:  AES-256-CBC (compatible)\n");
    printf("    Eliminar .encrypted: %s\n", global_remove_encrypted ? "Sí" : "No");
    printf("    Modo verbose:     %s\n", global_verbose ? "Sí" : "No");
    
    // Mostrar primeros bytes de la clave (para debugging)
    printf("    Clave (bytes):    ");
    for(int i = 0; i < 8 && i < AES_KEY_SIZE; i++) {
        printf("%02x", global_aesKey[i]);
    }
    printf("...\n");
    
    printf("\n[*] Iniciando descifrado recursivo...\n");
    printf("═══════════════════════════════════════════════════════════\n");
    
    // Inicializar OpenSSL
    OpenSSL_add_all_algorithms();
    ERR_load_crypto_strings();
    
    // Ejecutar descifrado recursivo
    time_t start_time = time(NULL);
    decrypt_directory_recursive(root_directory);
    time_t end_time = time(NULL);
    
    // Mostrar resumen
    printf("\n═══════════════════════════════════════════════════════════\n");
    printf("                  RESUMEN DEL DESCIFRADO\n");
    printf("═══════════════════════════════════════════════════════════\n");
    printf("    Directorio procesado:  %s\n", root_directory);
    printf("    Tiempo total:          %ld segundos\n", end_time - start_time);
    printf("    Archivos encontrados:  %d\n", global_files_found);
    printf("    Archivos descifrados:  %d ✓\n", global_files_decrypted);
    printf("    Archivos fallidos:     %d ✗\n", global_files_failed);
    printf("═══════════════════════════════════════════════════════════\n");
    
    if(global_files_decrypted > 0) {
        printf("\n[✓] DESCIFRADO EXITOSO\n");
        printf("    %d archivos recuperados en: %s\n", global_files_decrypted, root_directory);
        printf("\n    Clave utilizada: %s\n", keyHex);
    } else if(global_files_found == 0) {
        printf("\n[!] No se encontraron archivos *.encrypted\n");
        printf("    Verifica:\n");
        printf("    1. Que el ransomware se ejecutó en este directorio\n");
        printf("    2. Que los archivos tienen extensión .encrypted\n");
        printf("    3. Que estás usando la ruta correcta: %s\n", root_directory);
    } else {
        printf("\n[✗] DESCIFRADO FALLIDO\n");
        printf("    Posibles causas:\n");
        printf("    1. Clave AES incorrecta (usaste: %s)\n", keyHex);
        printf("    2. Los archivos fueron cifrados con otra versión del ransomware\n");
        printf("    3. Archivos corruptos\n");
        printf("\n    [DEBUG] Verifica que la clave sea exactamente:\n");
        printf("    %s\n", keyHex);
    }
    
    printf("\n═══════════════════════════════════════════════════════════\n");
    
    // Limpiar OpenSSL
    EVP_cleanup();
    ERR_free_strings();
    
    return (global_files_decrypted > 0) ? 0 : 1;
}
