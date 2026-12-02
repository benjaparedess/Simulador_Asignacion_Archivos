#include <iostream>
#include <vector>
#include <string>
#include <cstdlib>
#include <ctime>
#include <unistd.h>
#include <iomanip>
using namespace std;

// cuanto ocupa un puntero a un bloque (en bytes)
#define PUNTERO 4


// un segundo de la simulacion, en microsegundos (usleep recibe microsegundos)
// 1000000 es un segundo real, que es lo que pide el enunciado (2s, 5s y 30s)
// para probar mas rapido se puede bajar a 100000
#define SEGUNDO_US 1000000

// los tres mecanismos
#define CONTIGUA 1
#define ENLAZADA 2
#define INDEXADA 3

// datos que se piden por input
int disco_mb;
int bloque_kb;
int modo;
int min_kb;
int max_kb;

// el disco: una casilla por bloque, 0 si esta libre
// y si no el numero del archivo que lo ocupa
int num_bloques;
vector<int> disco;

struct Archivo {
    int numero;
    int tam_kb;
    int existe;            // 1 si sigue en el disco, 0 si lo eliminaron
    vector<int> bloques;   // bloques de datos, en el orden del archivo
    vector<int> indices;   // bloques indice (solo en indexada)
};

vector<Archivo> archivos;
// para las estadisticas del final
int eliminados = 0;
int total_accesos = 0;
int cant_accesos = 0;
double frag_max = 0;

// arma el disco con todos los bloques libres
void iniciar_disco() {
    num_bloques = disco_mb * 1024 / bloque_kb;
    disco.assign(num_bloques, 0);
}

// cuantos bloques libres hay en total
int bloques_libres() {
    int libres = 0;
    for (int i = 0; i < num_bloques; i++) {
        if (disco[i] == 0) {
            libres++;
        }
    }
    return libres;
}

// el hueco mas grande: la mayor cantidad de bloques libres seguidos
int hueco_mayor() {
    int mayor = 0;
    int seguidos = 0;
    for (int i = 0; i < num_bloques; i++) {
        if (disco[i] == 0) {
            seguidos++;
            if (seguidos > mayor) {
                mayor = seguidos;
            }
        } else {
            seguidos = 0;
        }
    }
    return mayor;
}

// porcentaje de los bloques libres que no estan en el hueco mas grande
double fragmentacion_externa() {
    int libres = bloques_libres();
    if (libres == 0) {
        return 0;
    }
    return 100.0 * (libres - hueco_mayor()) / libres;
}

// asignacion contigua: devuelve 0 si pudo, 1 si no queda espacio
// y 2 si queda espacio, pero no hay un hueco donde quepa seguido
int asignar_contigua(Archivo &a) {
    int necesarios = (a.tam_kb + bloque_kb - 1) / bloque_kb;
    if (necesarios > bloques_libres()) {
        return 1;
    }

    // se busca el primer hueco donde quepan
    int seguidos = 0;
    for (int i = 0; i < num_bloques; i++) {
        if (disco[i] == 0) {
            seguidos++;
        } else {
            seguidos = 0;
        }
        if (seguidos == necesarios) {
            for (int j = i - necesarios + 1; j <= i; j++) {
                disco[j] = a.numero;
                a.bloques.push_back(j);
            }
            return 0;
        }
    }
    return 2;
}

// en contigua el bloque se calcula directo, cuesta 1 acceso
int acceso_contigua(Archivo &a, int bloque_logico, int &bloque_fisico) {
    bloque_fisico = a.bloques[0] + bloque_logico;
    return 1;
}

// en cada bloque se pierden PUNTERO bytes para apuntar al bloque siguiente, y los bloques pueden estar en cualquier parte
int asignar_enlazada(Archivo &a) {
    int util = bloque_kb * 1024 - PUNTERO;
    int necesarios = (a.tam_kb * 1024 + util - 1) / util;
    if (necesarios > bloques_libres()) {
        return 1;
    }

    // se toman los primeros bloques libres que aparezcan
    for (int i = 0; i < num_bloques && (int)a.bloques.size() < necesarios; i++) {
        if (disco[i] == 0) {
            disco[i] = a.numero;
            a.bloques.push_back(i);
        }
    }
    return 0;
}
// hay que recorrer la cadena desde el primer bloque: bloque_logico + 1 accesos
int acceso_enlazada(Archivo &a, int bloque_logico, int &bloque_fisico) {
    bloque_fisico = a.bloques[bloque_logico];
    return bloque_logico + 1;
}

// cuántos punteros a datos pueden haber dentro de un bloque indice
// (el último puntero queda para encadenar otro bloque indice)
int punteros_por_indice() {
    return bloque_kb * 1024 / PUNTERO - 1;
}

// acá van los bloques índice con los punteros a los bloques de datos
int asignar_indexada(Archivo &a) {
    int datos = (a.tam_kb + bloque_kb - 1) / bloque_kb;
    int cant_indices = (datos + punteros_por_indice() - 1) / punteros_por_indice();
    int total = datos + cant_indices;
    if (total > bloques_libres()) {
        return 1;
    }

    // primero van los bloques indice y después los de datos, en los primeros libres
    int tomados = 0;
    for (int i = 0; i < num_bloques && tomados < total; i++) {
        if (disco[i] == 0) {
            disco[i] = a.numero;
            if (tomados < cant_indices) {
                a.indices.push_back(i);
            } else {
                a.bloques.push_back(i);
            }
            tomados++;
        }
    }
    return 0;
}

// se leen los bloques índice que haga falta y después el bloque de datos
int acceso_indexada(Archivo &a, int bloque_logico, int &bloque_fisico) {
    bloque_fisico = a.bloques[bloque_logico];
    return bloque_logico / punteros_por_indice() + 1 + 1;
}

// muestra el error y termina el programa
void error(string mensaje) {
    cout << "Dato invalido: " << mensaje << endl;
    exit(1);
}

int pedir_numero(string texto) {
    int n;
    cout << texto;
    cin >> n;
    if (cin.fail()) {
        error("hay que escribir un numero");
    }
    return n;
}

// pide los datos de la simulacion y revisa que esten bien
void leer_datos() {
    string nombre;

    disco_mb = pedir_numero("Tamaño del disco (MB): ");
    bloque_kb = pedir_numero("Tamaño de cada bloque (KB): ");
    cout << "Mecanismo de asignación (contigua, enlazada o indexada): ";
    cin >> nombre;
    min_kb = pedir_numero("Tamaño mínimo de los archivos (KB): ");
    max_kb = pedir_numero("Tamaño máximo de los archivos (KB): ");

    if (disco_mb <= 0 || bloque_kb <= 0) {
        error("el disco y el bloque tienen que ser mayores a 0");
    }
    if (bloque_kb > disco_mb * 1024) {
        error("el bloque no puede ser mas grande que el disco");
    }
    if (nombre == "contigua") {
        modo = CONTIGUA;
    } else if (nombre == "enlazada") {
        modo = ENLAZADA;
    } else if (nombre == "indexada") {
        modo = INDEXADA;
    } else {
        error("el mecanismo tiene que ser contigua, enlazada o indexada");
    }
    if (min_kb <= 0 || min_kb > max_kb) {
        error("el rango de archivos tiene que cumplir 0 < minimo <= maximo");
    }
}


// muestra una lista de bloques juntando los que van seguidos (3-7, 10, 12-13)
void mostrar_bloques(vector<int> &lista) {
    int n = lista.size();
    int i = 0;
    while (i < n) {
        int j = i;
        while (j + 1 < n && lista[j + 1] == lista[j] + 1) {
            j++;
        }
        if (j > i) {
            cout << lista[i] << "-" << lista[j];
        } else {
            cout << lista[i];
        }
        if (j + 1 < n) {
            cout << ", ";
        }
        i = j + 1;
    }
}

// muestra frag  externa y guarda la mas alta
void mostrar_fragmentacion() {
    double frag = fragmentacion_externa();
    if (frag > frag_max) {
        frag_max = frag;
    }
    cout << "    Fragmentación externa: " << frag << "% (bloques libres: " << bloques_libres()
         << ", hueco mayor: " << hueco_mayor() << ")" << endl;
}

// deja libres todos los bloques del archivo datos e indices...
void liberar_archivo(Archivo &a) {
    for (size_t i = 0; i < a.bloques.size(); i++) {
        disco[a.bloques[i]] = 0;
    }
    for (size_t i = 0; i < a.indices.size(); i++) {
        disco[a.indices[i]] = 0;
    }
    a.bloques.clear();
    a.indices.clear();
    a.existe = 0;
}

// asigna los bloques con el mecanismo que se eligio
int asignar(Archivo &a) {
    if (modo == CONTIGUA) {
        return asignar_contigua(a);
    }
    if (modo == ENLAZADA) {
        return asignar_enlazada(a);
    }
    return asignar_indexada(a);
}

// busca el bloque fisico de un bloque logico con el mecanismo que se eligio
int acceso(Archivo &a, int bloque_logico, int &bloque_fisico) {
    if (modo == CONTIGUA) {
        return acceso_contigua(a, bloque_logico, bloque_fisico);
    }
    if (modo == ENLAZADA) {
        return acceso_enlazada(a, bloque_logico, bloque_fisico);
    }
    return acceso_indexada(a, bloque_logico, bloque_fisico);
}


// crea un archivo de tamaño aleatorio dentro del rango y le asigna sus bloques
// devuelve lo mismo que asignar: 0 si se pudo, 1 sin espacio, 2 sin hueco seguido
int crear_archivo(int seg) {
    Archivo a;
    a.numero = archivos.size() + 1;
    a.tam_kb = min_kb + rand() % (max_kb - min_kb + 1);
    a.existe = 1;
    archivos.push_back(a);

    int resultado = asignar(archivos.back());
    if (resultado != 0) {
        archivos.pop_back();
        cout << "[" << seg << " s] No se pudo guardar un archivo de " << a.tam_kb << " KB" << endl;
        return resultado;
    }

    Archivo &nuevo = archivos.back();
    cout << "[" << seg << " s] Se crea el archivo " << nuevo.numero << " de " << nuevo.tam_kb
         << " KB, bloques: ";
    mostrar_bloques(nuevo.bloques);
    if (nuevo.indices.size() > 0) {
        cout << " | bloques indice: ";
        mostrar_bloques(nuevo.indices);
    }
    cout << endl;
    mostrar_fragmentacion();
    return 0;
}


// elige al azar un archivo que siga en el disco, devuelve -1 si no hay ninguno
int elegir_archivo() {
    vector<int> existentes;
    for (size_t i = 0; i < archivos.size(); i++) {
        if (archivos[i].existe) {
            existentes.push_back(i);
        }
    }
    if (existentes.size() == 0) {
        return -1;
    }
    return existentes[rand() % existentes.size()];
}

void eliminar_archivo(int seg) {
    int elegido = elegir_archivo();
    if (elegido == -1) {
        return;
    }
    Archivo &a = archivos[elegido];
    int cant = a.bloques.size() + a.indices.size();
    liberar_archivo(a);
    eliminados++;
    cout << "[" << seg << " s] Se elimina el archivo " << a.numero << " (" << cant
         << " bloques liberados)" << endl;
    mostrar_fragmentacion();
}

// simula el acceso a una posicion al azar de un archivo al azar
void acceder_archivo(int seg) {
    int elegido = elegir_archivo();
    if (elegido == -1) {
        return;
    }
    Archivo &a = archivos[elegido];

    // bytes de datos que guarda cada bloque (en enlazada el puntero ocupa lugar)
    int util = bloque_kb * 1024;
    if (modo == ENLAZADA) {
        util = util - PUNTERO;
    }
    int pos_kb = rand() % a.tam_kb;
    int bloque_logico = pos_kb * 1024 / util;

    int fisico;
    int accesos = acceso(a, bloque_logico, fisico);
    total_accesos += accesos;
    cant_accesos++;
    cout << "[" << seg << " s] Acceso al archivo " << a.numero << ", posición " << pos_kb
         << " KB: bloque lógico " << bloque_logico << ", bloque físico " << fisico
         << ", accesos necesarios: " << accesos << endl;
}

void mostrar_estadisticas() {
    int ocupados = num_bloques - bloques_libres();
    cout << endl << "---- Estadísticas ----" << endl;
    cout << "Utilización del disco: " << 100.0 * ocupados / num_bloques << "% ("
         << ocupados << " de " << num_bloques << " bloques)" << endl;
    cout << "Archivos creados: " << archivos.size() << endl;
    cout << "Archivos eliminados: " << eliminados << endl;
    cout << "Fragmentación externa final: " << fragmentacion_externa()
         << "% (la más alta fue " << frag_max << "%)" << endl;
    if (cant_accesos > 0) {
        cout << "Promedio de accesos para localizar un bloque: "
             << (double)total_accesos / cant_accesos << " (en " << cant_accesos
             << " accesos simulados)" << endl;
    } else {
        cout << "No se simuló ningún acceso" << endl;
    }
}


int main() {
    leer_datos();
    iniciar_disco();
    srand(time(NULL));
    cout << fixed << setprecision(2);

    cout << "Disco de " << disco_mb << " MB con bloques de " << bloque_kb << " KB ("
         << num_bloques << " bloques)" << endl;
    cout << "Archivos de " << min_kb << " a " << max_kb << " KB" << endl;

    // un ciclo por cada segundo de la simulacion
    for (int seg = 1; ; seg++) {
        usleep(SEGUNDO_US);
        if (seg % 2 == 0) {
            int resultado = crear_archivo(seg);
            if (resultado == 1) {
                cout << "Se termina la simulación: no queda espacio en el disco" << endl;
                break;
            }
            if (resultado == 2) {
                cout << "Se termina la simulación: queda espacio pero está fragmentado, "
                     << "no hay un hueco donde quepa el archivo" << endl;
                break;
            }
        }
        // pasados los primeros 30 segundos, cada 5 segundos
        if (seg >= 30 && seg % 5 == 0) {
            eliminar_archivo(seg);
            acceder_archivo(seg);
        }
    }

    mostrar_estadisticas();
    return 0;
}
