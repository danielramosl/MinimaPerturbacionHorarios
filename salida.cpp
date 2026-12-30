/** @file salida.cpp
 *  @brief Generación de CSV a partir del resultado de HiGHS.
 */
#include "salida.hpp"

#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <utility>

using namespace std;
namespace fs = std::filesystem;

namespace horarios {

Ejecucion::Ejecucion(const Instancia& datos, Resultado r, Dimensiones dimensiones)
    : resultado(move(r)), modelo(dimensiones) {
    if (resultado.solucion) {
        cambios = validar(datos, resultado.solucion->parejas);
        if (cambios->total() != resultado.solucion->costo)
            throw runtime_error("La perturbación recalculada difiere del objetivo de HiGHS");
    }
}

namespace {

/** @brief Crea un archivo sin sobrescribir y comprueba también el cierre del flujo. */
template<class Funcion>
void escribirCSV(const fs::path& ruta, Funcion escribir) {
    try {
        ofstream archivo;
        archivo.exceptions(ios::badbit | ios::failbit);
        archivo.open(ruta, ios::out | ios::noreplace);
        escribir(archivo);
        archivo.close();
    } catch (const ios_base::failure& error) {
        throw runtime_error("No se pudo escribir " + ruta.string() + " (" + error.what() + ")");
    }
}

/** @brief Duplica las comillas internas de los nombres que requieren comillas en CSV. */
string campo(const string& nombre) {
    if (nombre.find_first_of(",\"\r\n") == string::npos) return nombre;
    string texto = "\"";
    for (char c : nombre) {
        if (c == '"') texto += '"';
        texto += c;
    }
    return texto + '"';
}

/** @brief Distingue los dos desenlaces posibles al vencer el tiempo de búsqueda. */
string estado(const Resultado& r) {
    if (r.estado == Estado::Optimo) return "Optimo";
    if (r.estado == Estado::Infactible) return "Infactible";
    return r.solucion ? "LimiteConSolucion" : "LimiteSinSolucion";
}

/** @brief Registra una fila con el estado, los costos y las medidas de HiGHS. */
void resumen(ostream& out, const Ejecucion& e, optional<double> limite) {
    const Resultado& r = e.resultado;
    out << "HiGHS," << estado(r) << ',' << e.modelo.columnas << ',' << e.modelo.filas << ',';
    if (e.cambios)
        out << e.cambios->profesor << ',' << e.cambios->horario << ',' << e.cambios->total();
    else out << ",,";
    out << ',' << setprecision(15) << r.construccion.count() << ',' << r.resolucion.count() << ',';
    if (limite) out << *limite;
    out << ",1,0,"; // Un hilo y semilla cero en HiGHS.
    if (r.cotaInferior) out << *r.cotaInferior;
    out << ',' << (r.estado == Estado::Optimo) << '\n';
}

/** @brief Guarda solo los grupos originales cuya pareja cambió respecto de (f_0,c_0). */
void diferencias(ostream& out, const Instancia& datos, const Asignacion& final) {
    out << "clave_uea,grupo,profesor_anterior,profesor_nuevo,horario_anterior,horario_nuevo,costo,"
           "numero_economico_anterior,numero_economico_nuevo\n";
    for (size_t u = 0; u < datos.inicial.size(); ++u) {
        auto [a, h] = final[u];
        int costo = datos.costo(u, a, h);
        if (costo == 0) continue;
        auto [a0, h0] = datos.inicial[u];
        const auto& anterior = datos.profesores[a0];
        const auto& actual = datos.profesores[a];
        out << datos.oferta(u).clave << ',' << datos.grupos[u].numero << ','
            << campo(anterior.nombre) << ',' << campo(actual.nombre) << ','
            << h0 + 1 << ',' << h + 1 << ',' << costo << ','
            << anterior.economico << ',' << actual.economico << '\n';
    }
}

} // namespace

void guardar(const fs::path& entrada, const fs::path& salida, const Instancia& datos,
             const Ejecucion& ejecucion, optional<double> limite) {
    if (!fs::create_directories(salida) && (!fs::is_directory(salida) || !fs::is_empty(salida)))
        throw runtime_error("La carpeta de salida debe ser nueva o estar vacía (" + salida.string() + ")");

    escribirCSV(salida / "Resultados.csv", [&](ostream& out) {
        out << "metodo,estado,variables,restricciones,delta_P,delta_H,delta,construccion_s,"
               "resolucion_s,limite_s,hilos,semilla,cota_inferior,asignacion_exportada\n";
        resumen(out, ejecucion, limite);
    });
    if (ejecucion.resultado.estado != Estado::Optimo) return;

    const Asignacion& final = ejecucion.resultado.solucion.value().parejas;
    for (const auto* archivo : {"Profesores.csv", "UEA.csv", "ProfesoresUEA.csv", "Aulas.csv"})
        fs::copy_file(entrada / archivo, salida / archivo);
    escribirCSV(salida / "Cambios.csv", [&](ostream& out) { diferencias(out, datos, final); });

    // Para la próxima inscripción U' = X. La solicitud anterior ya se atendió.
    escribirCSV(salida / "GruposNuevos.csv", [](ostream& out) { out << "clave_uea,cantidad\n"; });
    escribirCSV(salida / "AsignacionInicial.csv", [&](ostream& out) {
        out << "clave_uea,grupo,numero_economico,horario\n";
        for (size_t u = 0; u < final.size(); ++u) {
            auto [a, h] = final[u];
            out << datos.oferta(u).clave << ',' << datos.grupos[u].numero << ','
                << datos.profesores[a].economico << ',' << h + 1 << '\n';
        }
    });
}

} // namespace horarios
