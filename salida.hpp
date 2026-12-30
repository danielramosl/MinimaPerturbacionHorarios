#pragma once

#include "metodos.hpp"

/** @file salida.hpp
 *  @brief Resultados comprobados y exportación de la siguiente oferta.
 */
namespace horarios {

using namespace std;

/** @brief Resultado de HiGHS con los cambios comprobados sobre U. */
struct Ejecucion {
    Resultado resultado;
    Dimensiones modelo;
    optional<Cambios> cambios;  /**< Vacío si HiGHS no encontró una solución. */

    /** @brief Valida la asignación y comprueba su costo antes de publicar el resultado. */
    Ejecucion(const Instancia& datos, Resultado r, Dimensiones dimensiones);
};

/**
 * @brief Escribe los resultados y, si hay óptimo probado, los seis CSV de la siguiente oferta.
 * @param entrada Carpeta con los catálogos originales.
 * @param salida Carpeta nueva o vacía.
 * @param datos Instancia resuelta.
 * @param ejecucion Resultado validado de HiGHS.
 * @param limite Segundos permitidos para HiGHS, si se fijó un límite.
 */
void guardar(const filesystem::path& entrada, const filesystem::path& salida,
             const Instancia& datos, const Ejecucion& ejecucion, optional<double> limite);

} // namespace horarios
