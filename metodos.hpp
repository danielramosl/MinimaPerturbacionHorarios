#pragma once

#include "instancia.hpp"
#include <chrono>
#include <optional>

/** @file metodos.hpp
 *  @brief Resolución del modelo binario con HiGHS.
 */
namespace horarios {

using namespace std;
using Reloj = chrono::steady_clock;
using Segundos = chrono::duration<double>;

/** @brief Motivo de terminación. Un límite puede dejar una solución factible. */
enum class Estado { Optimo, Infactible, Limite };

/** @brief Asignación completa y valor objetivo devueltos por HiGHS. */
struct Solucion {
    Asignacion parejas;
    int costo;
};

/** @brief Evidencia y tiempos de una ejecución aislada, sin incluir la lectura de CSV. */
struct Resultado {
    Estado estado = Estado::Limite;
    optional<Solucion> solucion;
    Segundos construccion{};
    Segundos resolucion{};
    optional<double> cotaInferior;  /**< Cota dual del modelo entero, si está disponible. */
};

/** @brief Dimensiones de la matriz original, antes del preprocesamiento. */
struct Dimensiones {
    size_t columnas;
    size_t filas;
    size_t elementos;  /**< Número de coeficientes distintos de cero. */
};

/**
 * @brief Resuelve la formulación binaria y recupera la asignación en el orden de X.
 * @param datos Instancia validada.
 * @param limite Segundos permitidos para resolver. nullopt indica tiempo ilimitado.
 * @param modelo Recibe las dimensiones de la matriz entregada a HiGHS.
 */
Resultado resolverHighs(const Instancia& datos, optional<double> limite, Dimensiones& modelo);

} // namespace horarios
