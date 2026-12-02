# Simulador de asignación de archivos

Tarea 3 - Sistemas Operativos
Alumnos: Benjamín Paredes y Christián Pereira

Simula cómo un disco asigna bloques a archivos con tres mecanismos: contigua, enlazada e indexada. Cada 2 segundos se crea un archivo de tamaño aleatorio, y desde los 30 segundos, cada 5 segundos, se elimina un archivo y se accede a una posición de otro.

## Compilar y ejecutar

    g++ -Wall -Wextra -std=c++17 simulador.cpp -o simulador -lpthread
    ./simulador

El programa pide por pantalla, en este orden:

- tamaño del disco (MB)
- tamaño de cada bloque (KB)
- mecanismo de asignación (`contigua`, `enlazada` o `indexada`)
- tamaño mínimo y tamaño máximo de los archivos (KB)

Se ingresan números enteros. Si un dato es inválido, el programa muestra el error y termina.

Ejemplo usado en las pruebas: 2 MB, bloques de 4 KB, archivos de 20 a 100 KB (512 bloques). Una simulación dura aproximadamente entre 1 y 2 minutos (varía porque es aleatoria).

## Cómo funciona

El disco es un arreglo con una casilla por bloque: 0 si está libre y, si no, el número del archivo que lo ocupa. Cada archivo guarda la lista de sus bloques de datos y, en indexada, la de sus bloques índice, así siempre se sabe dónde está cada parte.

Un ciclo cuenta segundos:

- en los segundos pares se crea un archivo con tamaño al azar dentro del rango y se le asignan bloques;
- desde el segundo 30, en los múltiplos de 5, se elimina un archivo al azar (se liberan todos sus bloques) y se simula el acceso a una posición lógica de otro archivo al azar, mostrando el bloque lógico, el bloque físico y los accesos necesarios.

Después de cada creación y eliminación se muestra la fragmentación externa. La simulación termina cuando un archivo nuevo no se puede guardar y al final muestra las estadísticas: utilización del disco, archivos creados y eliminados, fragmentación externa (final y máxima) y promedio de accesos.

## Los tres mecanismos

- **Contigua:** se busca el primer hueco de bloques seguidos donde quepa el archivo. Si hay espacio libre en total pero no junto, la simulación termina por fragmentación. Un acceso cuesta 1, porque el bloque se calcula directo (inicio + bloque lógico).
- **Enlazada:** cada bloque guarda un puntero de 4 bytes al siguiente, así que guarda 4 bytes menos de datos y los archivos usan más bloques. Los bloques pueden estar dispersos. Para llegar al bloque lógico k hay que recorrer la cadena desde el primero: k + 1 accesos.
- **Indexada:** cada archivo tiene bloques índice con punteros a sus bloques de datos. En un bloque índice caben (bloque / 4 bytes) - 1 punteros, y el último queda para encadenar otro índice si el archivo es muy grande. Un acceso cuesta los bloques índice que haya que leer más 1 de datos (normalmente 2).

## Funciones
| Función | Qué hace |
|---|---|
| `leer_datos`, `pedir_numero`, `error` | Piden y validan los parámetros |
| `iniciar_disco` | Crea el disco con todos los bloques libres |
| `bloques_libres`, `hueco_mayor`, `fragmentacion_externa` | Miden el estado del disco |
| `asignar_contigua`, `asignar_enlazada`, `asignar_indexada` | Asignan bloques según el mecanismo |
| `acceso_contigua`, `acceso_enlazada`, `acceso_indexada` | Ubican el bloque físico y cuentan accesos |
| `punteros_por_indice` | Punteros a datos que caben en un bloque índice |
| `asignar`, `acceso` | Escogen la función según el mecanismo |
| `crear_archivo`, `eliminar_archivo`, `acceder_archivo` | Eventos de la simulación |
| `liberar_archivo`, `elegir_archivo` | Liberan bloques y eligen un archivo existente |
| `mostrar_bloques`, `mostrar_fragmentacion`, `mostrar_estadisticas` | Salida por pantalla |

## Decisiones de diseño y supuestos

- No se usan hilos: el enunciado pide eventos periódicos, no concurrencia.
- Los tamaños de archivo se ingresan en KB.
- Un puntero ocupa 4 bytes.
- Los eventos periódicos parten en el segundo 30 y siguen cada 5 segundos.
- La fragmentación externa es el porcentaje de los bloques libres que no está en el hueco libre más grande (0 % si todo el espacio libre está junto).
- La posición de un acceso es un valor al azar, en KB, dentro del archivo elegido.
- La utilización del disco cuenta los bloques ocupados, que ya incluyen punteros e índices.
- Para probar más rápido se puede bajar `SEGUNDO_US` en el código (100000 en vez de 1000000). Para la entrega queda en 1000000.