/** @file instancia.cpp
 *  @brief Lectura de catálogos y validación independiente de las asignaciones.
 */
#include "instancia.hpp"

#include <algorithm>
#include <charconv>
#include <format>
#include <fstream>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>

using namespace std;

namespace horarios {
namespace {

/** @brief Separa una fila CSV. Admite comas y comillas dobles escapadas entre comillas. */
vector<string> campos(const string& linea) {
    vector<string> fila;
    size_t i = 0;
    while (true) {
        string valor;
        if (i < linea.size() && linea[i] == '"') {
            ++i;
            while (true) {
                if (i == linea.size()) throw runtime_error("Falta cerrar una comilla");
                char c = linea[i++];
                if (c == '"') {
                    if (i == linea.size() || linea[i] != '"') break;
                    ++i;
                }
                valor += c;
            }
            if (i < linea.size() && linea[i] != ',')
                throw runtime_error("Texto después de cerrar las comillas");
        } else {
            while (i < linea.size() && linea[i] != ',') {
                if (linea[i] == '"') throw runtime_error("Comilla inesperada");
                valor += linea[i++];
            }
        }
        if (valor.empty()) throw runtime_error("Campo vacío");
        fila.push_back(move(valor));
        if (i == linea.size()) return fila;
        ++i;
    }
}

/**
 * @brief Procesa cada registro de un CSV y añade el archivo y la línea a los errores.
 * @param procesar Operación que incorpora una fila válida a la instancia.
 */
template<class Funcion>
void leerCSV(const filesystem::path& ruta, const string& cabecera, Funcion procesar) {
    ifstream entrada(ruta);
    if (!entrada) throw runtime_error("No se pudo abrir " + ruta.string());
    const auto columnas = campos(cabecera);
    string linea;
    size_t numero = 0;
    try {
        while (getline(entrada, linea)) {
            ++numero;
            if (linea.ends_with('\r')) linea.pop_back();
            if (numero == 1 && linea.starts_with("\xEF\xBB\xBF")) linea.erase(0, 3);
            if (numero > 1 && linea.empty()) continue;
            const auto fila = campos(linea);
            if (numero == 1) {
                if (fila != columnas) throw runtime_error("Se esperaba " + cabecera);
                continue;
            }
            if (fila.size() != columnas.size()) throw runtime_error("Número de campos incorrecto");
            procesar(fila);
        }
        if (entrada.bad()) throw runtime_error("Error de lectura");
        if (!numero) throw runtime_error("Falta la cabecera");
    } catch (const runtime_error& error) {
        throw runtime_error(ruta.string() + " [" + to_string(numero) + "] " + error.what());
    }
}

/** @brief Convierte el decimal directamente al tipo de destino y comprueba su rango. */
template<class T = int>
T entero(const string& texto, T minimo = 0) {
    T valor;
    const char* fin = texto.data() + texto.size();
    auto [p, error] = from_chars(texto.data(), fin, valor);
    if (error != errc{} || p != fin || valor < minimo)
        throw runtime_error("Entero fuera de rango o inválido (" + texto + ")");
    return valor;
}

/** @brief Traduce las claves del catálogo a índices consecutivos para los vectores. */
template<class Clave>
using Indices = map<Clave, size_t>;

/** @brief Asocia una clave externa única con la posición del siguiente registro. */
template<class Clave>
void registrar(Indices<Clave>& indices, const Clave& clave) {
    if (!indices.emplace(clave, indices.size()).second)
        throw runtime_error(format("Clave duplicada ({})", clave));
}

/** @brief Resuelve una referencia sin insertar claves ausentes en el catálogo. */
template<class Clave>
size_t buscar(const Indices<Clave>& indices, const Clave& clave) {
    auto it = indices.find(clave);
    if (it == indices.end()) throw runtime_error(format("Clave desconocida ({})", clave));
    return it->second;
}

/** @brief Verifica las parejas de U o de X reconstruyendo las ocupaciones desde cero. */
Cambios comprobar(const Instancia& datos, const Asignacion& solucion) {
    vector<int> carga(datos.profesores.size());
    set<pair<size_t, size_t>> ocupados;
    map<pair<size_t, size_t>, int> uso;
    Cambios cambios;
    for (size_t u = 0; u < solucion.size(); ++u) {
        const auto& curso = datos.oferta(u);
        auto [a, h] = solucion[u];
        const string id = format("UEA {}, grupo {}", curso.clave, datos.grupos[u].numero);
        if (!ranges::contains(curso.profesores, a) || !ranges::contains(curso.horarios, h))
            throw runtime_error(id + " tiene un profesor u horario inadmisible");
        if (++carga[a] > datos.profesores[a].capacidad)
            throw runtime_error(id + " excede la carga de " + datos.profesores[a].nombre);
        if (!ocupados.emplace(a, h).second)
            throw runtime_error(id + " causa un empalme de " + datos.profesores[a].nombre);
        if (++uso[{h, curso.tipo}] > datos.aulas[curso.tipo].cantidad)
            throw runtime_error(id + " excede la disponibilidad de aulas");
        if (u < datos.inicial.size()) {
            cambios.profesor += a != datos.inicial[u].profesor;
            cambios.horario += h != datos.inicial[u].horario;
        }
    }
    return cambios;
}

} // namespace

Cambios validar(const Instancia& datos, const Asignacion& solucion) {
    if (solucion.size() != datos.grupos.size())
        throw runtime_error("Debe haber exactamente una pareja por grupo de X");
    return comprobar(datos, solucion);
}

Instancia leerInstancia(const filesystem::path& carpeta, size_t numHorarios) {
    if (numHorarios < 1 || numHorarios > 20)
        throw runtime_error("El número de horarios debe estar entre 1 y 20");
    Instancia datos;
    datos.numHorarios = numHorarios;
    Indices<uint64_t> profesores, ueas;
    Indices<string> aulas;

    leerCSV(carpeta / "Profesores.csv", "numero_economico,nombre,carga_maxima",
            [&](const auto& f) {
        uint64_t economico = entero<uint64_t>(f[0]);
        registrar(profesores, economico);
        datos.profesores.push_back({economico, f[1], entero(f[2])});
    });
    leerCSV(carpeta / "Aulas.csv", "tipo_aula,cantidad", [&](const auto& f) {
        registrar(aulas, f[0]);
        datos.aulas.push_back({f[0], entero(f[1])});
    });
    leerCSV(carpeta / "UEA.csv", "clave_uea,nombre,patron_semanal,tipo_aula",
            [&](const auto& f) {
        uint64_t clave = entero<uint64_t>(f[0]);
        registrar(ueas, clave);
        UEA curso{clave, f[1], buscar(aulas, f[3]), {}, {}};
        if (f[2] != "LMV" && f[2] != "MJ") throw runtime_error("Se esperaba LMV o MJ");
        // En el catálogo externo, 1 a 10 son LMV y 11 a 20 son MJ.
        for (size_t h = 0; h < numHorarios; ++h)
            if ((h < 10) == (f[2] == "LMV")) curso.horarios.push_back(h);
        datos.ueas.push_back(move(curso));
    });
    leerCSV(carpeta / "ProfesoresUEA.csv", "numero_economico,clave_uea", [&](const auto& f) {
        size_t a = buscar(profesores, entero<uint64_t>(f[0]));
        size_t i = buscar(ueas, entero<uint64_t>(f[1]));
        auto& admisibles = datos.ueas[i].profesores;
        if (ranges::contains(admisibles, a)) throw runtime_error("Compatibilidad duplicada");
        admisibles.push_back(a);
    });

    set<pair<size_t, int>> originales;
    vector<int> ultimo(ueas.size());
    leerCSV(carpeta / "AsignacionInicial.csv", "clave_uea,grupo,numero_economico,horario",
            [&](const auto& f) {
        size_t i = buscar(ueas, entero<uint64_t>(f[0]));
        int grupo = entero(f[1], 1);
        if (!originales.emplace(i, grupo).second) throw runtime_error("Grupo duplicado");
        ultimo[i] = max(ultimo[i], grupo);
        datos.grupos.push_back({i, grupo});
        size_t a = buscar(profesores, entero<uint64_t>(f[2]));
        datos.inicial.push_back({a, size_t(entero(f[3], 1) - 1)});
    });
    comprobar(datos, datos.inicial);

    set<size_t> solicitadas;
    leerCSV(carpeta / "GruposNuevos.csv", "clave_uea,cantidad", [&](const auto& f) {
        size_t i = buscar(ueas, entero<uint64_t>(f[0]));
        if (!solicitadas.insert(i).second) throw runtime_error("UEA repetida en la solicitud");
        int cantidad = entero(f[1]);
        if (cantidad > numeric_limits<int>::max() - ultimo[i])
            throw runtime_error("Número de grupo fuera de rango");
        for (int j = 0; j < cantidad; ++j)
            datos.grupos.push_back({i, ++ultimo[i]});
    });
    return datos;
}

} // namespace horarios
