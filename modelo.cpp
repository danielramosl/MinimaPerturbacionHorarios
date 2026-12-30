/** @file modelo.cpp
 *  @brief Formulación binaria del artículo mediante la interfaz C++ de HiGHS.
 */
#include "metodos.hpp"
#include "Highs.h"

#include <cmath>
#include <limits>
#include <stdexcept>

using namespace std;

namespace horarios {
namespace {

/** @brief Identifica una columna de Q para invertir la transformación tras resolver. */
struct Terna {
    size_t u, a, h;
};

constexpr double tolerancia = 1e-6;

/** @brief Evita truncar índices al pasar a la representación de HiGHS. */
HighsInt indice(size_t i) {
    if (i > numeric_limits<HighsInt>::max())
        throw overflow_error("La matriz excede el tamaño admitido por HighsInt");
    return static_cast<HighsInt>(i);
}

/** @brief Construye la matriz dispersa por columnas y conserva la terna de cada una. */
HighsLp construir(const Instancia& datos, vector<Terna>& ternas) {
    const size_t X = datos.grupos.size(), P = datos.profesores.size();
    const size_t H = datos.numHorarios, T = datos.aulas.size();

    // Inicio de cada bloque de filas. Las filas de asignación comienzan en cero.
    const size_t carga = X;
    const size_t empalme = carga + P;
    const size_t aulas = empalme + P * H;

    HighsLp lp;
    lp.sense_ = ObjSense::kMinimize;
    lp.num_row_ = indice(aulas + H * T);
    lp.row_lower_.assign(lp.num_row_, -kHighsInf);
    lp.row_upper_.assign(lp.num_row_, 1.0);
    for (size_t u = 0; u < X; ++u) lp.row_lower_[u] = 1.0;
    for (size_t a = 0; a < P; ++a) lp.row_upper_[carga + a] = datos.profesores[a].capacidad;
    for (size_t h = 0; h < H; ++h)
        for (size_t t = 0; t < T; ++t)
            lp.row_upper_[aulas + h * T + t] = datos.aulas[t].cantidad;

    auto& matriz = lp.a_matrix_;
    matriz.format_ = MatrixFormat::kColwise;
    matriz.start_ = {0};
    for (size_t u = 0; u < X; ++u) {
        const UEA& curso = datos.oferta(u);
        for (size_t a : curso.profesores) {
            for (size_t h : curso.horarios) {
                ternas.push_back({u, a, h});
                lp.col_cost_.push_back(datos.costo(u, a, h));
                matriz.index_.push_back(indice(u));
                matriz.index_.push_back(indice(carga + a));
                matriz.index_.push_back(indice(empalme + a * H + h));
                matriz.index_.push_back(indice(aulas + h * T + curso.tipo));
                matriz.start_.push_back(indice(matriz.index_.size()));
            }
        }
    }
    matriz.value_.assign(matriz.index_.size(), 1.0);
    lp.num_col_ = indice(ternas.size());
    lp.col_lower_.assign(lp.num_col_, 0.0);
    lp.col_upper_.assign(lp.num_col_, 1.0);
    lp.integrality_.assign(lp.num_col_, HighsVarType::kInteger);
    return lp;
}

/** @brief Lee las columnas originales y exige exactamente una activa por grupo. */
Solucion recuperar(const Highs& highs, const vector<Terna>& ternas, size_t grupos) {
    const auto& valores = highs.getSolution().col_value;
    if (valores.size() != ternas.size()) throw runtime_error("Faltan columnas en la solución");
    Asignacion parejas(grupos);
    vector<bool> asignado(grupos);
    for (size_t j = 0; j < valores.size(); ++j) {
        double x = valores[j];
        if (abs(x) <= tolerancia) continue;
        if (!isfinite(x) || abs(x - 1.0) > tolerancia)
            throw runtime_error("HiGHS devolvió una variable fuera del dominio binario");
        auto [u, a, h] = ternas[j];
        if (asignado[u]) throw runtime_error("HiGHS asignó dos veces un grupo");
        asignado[u] = true;
        parejas[u] = {a, h};
    }
    for (bool presente : asignado)
        if (!presente) throw runtime_error("HiGHS dejó un grupo sin asignar");

    double z = highs.getObjectiveValue();
    if (!isfinite(z) || z < -tolerancia || z > 2.0 * grupos + tolerancia ||
        abs(z - round(z)) > tolerancia)
        throw runtime_error("Valor objetivo inválido en la solución de HiGHS");
    return {move(parejas), static_cast<int>(round(z))};
}

} // namespace

Resultado resolverHighs(const Instancia& datos, optional<double> limite, Dimensiones& modelo) {
    Resultado resultado;
    auto inicio = Reloj::now();
    vector<Terna> ternas;
    HighsLp lp = construir(datos, ternas);
    modelo = {ternas.size(), size_t(lp.num_row_), lp.a_matrix_.index_.size()};

    // Si Q es vacío, las igualdades de cobertura solo se cumplen cuando X es vacío.
    if (ternas.empty()) {
        resultado.estado = datos.grupos.empty() ? Estado::Optimo : Estado::Infactible;
        if (datos.grupos.empty()) resultado.solucion = Solucion{{}, 0};
        resultado.construccion = Reloj::now() - inicio;
        return resultado;
    }

    Highs highs;
    auto opcion = [&](const string& nombre, auto valor) {
        if (highs.setOptionValue(nombre, valor) != HighsStatus::kOk)
            throw runtime_error("HiGHS rechazó la opción " + nombre);
    };
    opcion("output_flag", false);
    opcion("threads", 1);
    opcion("random_seed", 0);
    opcion("mip_abs_gap", 0.0);
    opcion("mip_rel_gap", 0.0);
    opcion("mip_feasibility_tolerance", tolerancia);
    if (limite) opcion("time_limit", *limite);
    if (highs.passModel(move(lp)) == HighsStatus::kError)
        throw runtime_error("HiGHS rechazó el modelo");
    auto preparado = Reloj::now();
    resultado.construccion = preparado - inicio;
    auto ejecucion = highs.run();
    resultado.resolucion = Reloj::now() - preparado;
    if (ejecucion == HighsStatus::kError) throw runtime_error("Falló la ejecución de HiGHS");

    auto estado = highs.getModelStatus();
    if (estado == HighsModelStatus::kInfeasible) {
        resultado.estado = Estado::Infactible;
        return resultado;
    }
    if (estado != HighsModelStatus::kOptimal && estado != HighsModelStatus::kTimeLimit)
        throw runtime_error("HiGHS terminó con estado " + highs.modelStatusToString(estado));

    const auto& info = highs.getInfo();
    if (info.valid && isfinite(info.mip_dual_bound)) resultado.cotaInferior = info.mip_dual_bound;
    if (highs.getSolution().value_valid && info.primal_solution_status == kSolutionStatusFeasible)
        resultado.solucion = recuperar(highs, ternas, datos.grupos.size());
    if (estado == HighsModelStatus::kOptimal) {
        // El costo es entero. La cota debe excluir una mejora de al menos una unidad.
        if (!resultado.solucion || !resultado.cotaInferior ||
            *resultado.cotaInferior <= resultado.solucion->costo - 1 + tolerancia)
            throw runtime_error("No se pudo verificar la certificación de HiGHS");
        resultado.estado = Estado::Optimo;
    }
    return resultado;
}

} // namespace horarios
