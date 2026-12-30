/** @file main.cpp
 *  @brief Interfaz de terminal para resolver con HiGHS y exportar la programación.
 */
#include "salida.hpp"
#include "HConfig.h"

#include <charconv>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <utility>

using namespace std;
using namespace horarios;

namespace {

/** @brief Parámetros de la instancia, la resolución y la exportación. */
struct Opciones {
    size_t horarios = 20;
    optional<double> limite;
    optional<filesystem::path> salida;
};

/** @brief Muestra la sintaxis y un ejemplo reproducible del artículo. */
void ayuda() {
    cout << "Uso: ./horarios CARPETA [--horarios N]"
            " [--limite SEGUNDOS] [--salida CARPETA]\n"
            "Ejemplo: ./horarios datos/prueba --horarios 5 --salida datos/ejecucion1\n"
            "La carpeta de salida debe ser nueva o estar vacía.\n"
            "Por defecto se usan 20 horarios y HiGHS sin límite de tiempo.\n";
}

/** @brief Exige consumir el argumento numérico completo. */
template<class T>
T numero(string_view texto) {
    T valor;
    auto fin = texto.data() + texto.size();
    auto [p, error] = from_chars(texto.data(), fin, valor);
    if (error != errc{} || p != fin)
        throw runtime_error("Valor numérico inválido (" + string(texto) + ")");
    return valor;
}

/** @brief Interpreta las opciones situadas después de la carpeta. */
Opciones opciones(int argc, char* argv[]) {
    Opciones op;
    for (int i = 2; i < argc; i += 2) {
        string clave = argv[i];
        if (clave != "--horarios" && clave != "--metodo" && clave != "--salida" && clave != "--limite")
            throw runtime_error("Opción desconocida (" + clave + ")");
        if (i + 1 == argc) throw runtime_error("Falta el valor de " + clave);
        string valor = argv[i + 1];
        if (clave == "--horarios") {
            op.horarios = numero<size_t>(valor);
        } else if (clave == "--metodo") {
            // Conservar la opción explícita de HiGHS en los comandos anteriores.
            if (valor != "highs") throw runtime_error("El único método disponible es HiGHS");
        } else if (clave == "--salida") {
            if (valor.empty()) throw runtime_error("Falta la carpeta de salida");
            op.salida = valor;
        } else if (clave == "--limite") {
            double segundos = numero<double>(valor);
            if (!isfinite(segundos) || segundos < 0)
                throw runtime_error("El límite debe ser finito y no negativo");
            op.limite = segundos;
        }
    }
    return op;
}

/** @brief Publica las parejas ya verificadas con sus claves externas. */
void informar(const Instancia& datos, const Ejecucion& ejecucion) {
    const Resultado& r = ejecucion.resultado;
    cout << "Construcción (s): " << r.construccion.count()
         << "\nResolución (s): " << r.resolucion.count() << '\n';
    if (r.estado == Estado::Infactible) {
        cout << "Infactibilidad probada\n";
        return;
    }
    if (r.cotaInferior) cout << "Cota inferior: " << *r.cotaInferior << '\n';
    if (!r.solucion) {
        cout << "Límite de tiempo sin solución factible\n";
        return;
    }
    const auto& parejas = r.solucion->parejas;
    const Cambios& cambios = ejecucion.cambios.value();
    cout << (r.estado == Estado::Optimo ? "Óptimo probado" : "Límite de tiempo con solución factible")
         << "\nCambios de profesor: " << cambios.profesor
         << "\nCambios de horario: " << cambios.horario
         << "\nPerturbación: " << cambios.total() << '\n';
    cout << "UEA\tGrupo\tEconómico\tProfesor\tHorario\tCosto\n";
    for (size_t u = 0; u < parejas.size(); ++u) {
        auto [a, h] = parejas[u];
        const Profesor& profesor = datos.profesores[a];
        cout << datos.oferta(u).clave << '\t' << datos.grupos[u].numero << '\t'
             << profesor.economico << "\t\t" << profesor.nombre << "\t\t"
             << h + 1 << '\t' << datos.costo(u, a, h);
        if (u >= datos.inicial.size()) cout << " (nuevo)";
        cout << '\n';
    }
}

} // namespace

/** @return Cero para una ejecución válida, uno por error y dos si falta la carpeta. */
int main(int argc, char* argv[]) {
    if (argc < 2 || string_view(argv[1]) == "--help") {
        ayuda();
        return argc < 2 ? 2 : 0;
    }
    try {
        Opciones op = opciones(argc, argv);
        const Instancia datos = leerInstancia(argv[1], op.horarios);
        cout << "Instancia: " << argv[1] << "\nOriginales: " << datos.inicial.size()
             << "  Nuevos: " << datos.grupos.size() - datos.inicial.size()
             << "  Horarios: " << datos.numHorarios << "\nHilos de HiGHS: 1\n";
        if (op.limite) cout << "Límite de HiGHS (s): " << *op.limite << '\n';
        else cout << "Sin límite de tiempo\n";

        cout << "\nHiGHS " << HIGHS_VERSION_MAJOR << '.' << HIGHS_VERSION_MINOR << '.'
             << HIGHS_VERSION_PATCH << "  Semilla: 0\n";
        Dimensiones modelo;
        Resultado highs = resolverHighs(datos, op.limite, modelo);
        Ejecucion ejecucion(datos, move(highs), modelo);
        cout << "Variables: " << modelo.columnas << "  Restricciones: " << modelo.filas
             << "  Coeficientes no nulos: " << modelo.elementos << '\n';
        informar(datos, ejecucion);
        if (op.salida) {
            guardar(argv[1], *op.salida, datos, ejecucion, op.limite);
            cout << "\nResultados en " << op.salida->string() << '\n';
            if (ejecucion.resultado.estado == Estado::Optimo)
                cout << "Asignación óptima de HiGHS exportada.\n";
            else cout << "Sin óptimo probado. Se guardó solo Resultados.csv.\n";
        }
    } catch (const exception& error) {
        cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
