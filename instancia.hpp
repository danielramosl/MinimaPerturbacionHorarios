#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

/** @file instancia.hpp
 *  @brief Datos comunes del modelo de mínima perturbación.
 *
 *  Los índices de los vectores empiezan en cero, incluido el horario h.
 *  Los identificadores externos son valores numéricos independientes de los índices.
 */
namespace horarios {

using namespace std;

/** @brief Profesor a del conjunto P. */
struct Profesor {
    uint64_t economico; /**< Número económico del profesor. */
    string nombre;
    int capacidad;      /**< Carga máxima trimestral p_a, medida en grupos. */
};

/** @brief Inventario constante s_t de aulas intercambiables. */
struct TipoAula {
    string nombre;
    int cantidad;
};

/** @brief Datos que comparten todos los grupos de una UEA. */
struct UEA {
    uint64_t clave;             /**< Clave institucional de la UEA. */
    string nombre;
    size_t tipo;                /**< Índice del tipo de aula requerido. */
    vector<size_t> profesores;  /**< A(u), índices de los profesores admisibles. */
    vector<size_t> horarios;    /**< L(u), índices de los horarios del patrón. */
};

/** @brief Identidad de u, independiente del profesor que lo imparta. */
struct Grupo {
    size_t uea;
    int numero;  /**< Consecutivo local dentro de la UEA. */
};

/** @brief Decisión (a,h) para un grupo. */
struct Pareja {
    size_t profesor;
    size_t horario;
};

/** @brief Asignación indexada por grupo, con una pareja por cada u. */
using Asignacion = vector<Pareja>;

/** @brief Instancia del artículo con los grupos de U seguidos de los de N. */
struct Instancia {
    size_t numHorarios;          /**< Cardinalidad de H. */
    vector<Profesor> profesores;
    vector<TipoAula> aulas;
    vector<UEA> ueas;
    vector<Grupo> grupos;        /**< X = U unión N. */
    Asignacion inicial;          /**< (f_0,c_0) solo para los primeros |U| grupos. */

    /** @brief Devuelve los datos de la UEA del grupo u. */
    const UEA& oferta(size_t u) const {
        return ueas[grupos[u].uea];
    }

    /** @brief Calcula w(u,a,h). Cada componente modificada aporta una unidad. */
    int costo(size_t u, size_t a, size_t h) const {
        if (u >= inicial.size()) return 0;
        return (a != inicial[u].profesor) + (h != inicial[u].horario);
    }
};

/** @brief Desglose de la perturbación respecto de la programación publicada. */
struct Cambios {
    int profesor = 0;
    int horario = 0;

    /** @return Perturbación total, con el mismo peso para ambos componentes. */
    int total() const { return profesor + horario; }
};

/**
 * @brief Lee los seis CSV, genera los grupos nuevos y comprueba la asignación inicial.
 * @param carpeta Directorio de la instancia.
 * @param numHorarios Primeros horarios habilitados del catálogo 1 a 20.
 * @throws runtime_error Si los datos son inconsistentes o la asignación inicial es inválida.
 */
Instancia leerInstancia(const filesystem::path& carpeta, size_t numHorarios = 20);

/**
 * @brief Comprueba una asignación de X a partir de los datos de la instancia.
 * @return Cambios recalculados directamente a partir de las parejas de U.
 * @throws runtime_error Si falta un grupo o se viola alguna restricción.
 */
Cambios validar(const Instancia& instancia, const Asignacion& solucion);

} // namespace horarios
