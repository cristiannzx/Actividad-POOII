#pragma once
#include <algorithm>
#include <cmath>

// Geometría independiente de Qt: el costo del fondo no depende de la distancia GPS.
struct CuadriculaMapa {
    static constexpr int MaxColumnas = 26;
    static constexpr int MaxFilas = 20;
    double x = 0, y = 0, pasoX = 80, pasoY = 46;
    int columnas = 0, filas = 0;
    bool detalles = false;

    static CuadriculaMapa calcular(double izquierda, double arriba,
                                  double derecha, double abajo, double zoom) {
        CuadriculaMapa g;
        if (!std::isfinite(izquierda) || !std::isfinite(arriba) ||
            !std::isfinite(derecha) || !std::isfinite(abajo) ||
            !std::isfinite(zoom) || zoom <= 0 || derecha <= izquierda || abajo <= arriba)
            return g;
        const double ancho = derecha - izquierda, alto = abajo - arriba;
        // Agrupar manzanas al alejarse o al ampliar el área visible.
        const double requerido = std::max({1., ancho/(80*(MaxColumnas-2)),
                                           alto/(46*(MaxFilas-2)), 24./(46*zoom)});
        const double factor = std::pow(2., std::ceil(std::log2(requerido)));
        if (!std::isfinite(factor)) return g;
        g.pasoX *= factor; g.pasoY *= factor;
        if (!std::isfinite(g.pasoX) || !std::isfinite(g.pasoY)) return CuadriculaMapa{};
        g.x = std::floor(izquierda/g.pasoX)*g.pasoX;
        g.y = std::floor(arriba/g.pasoY)*g.pasoY;
        if (!std::isfinite(g.x) || !std::isfinite(g.y)) return CuadriculaMapa{};
        g.columnas = static_cast<int>(std::clamp(std::ceil((derecha-g.x)/g.pasoX), 0., double(MaxColumnas)));
        g.filas = static_cast<int>(std::clamp(std::ceil((abajo-g.y)/g.pasoY), 0., double(MaxFilas)));
        g.detalles = factor == 1. && zoom >= .8;
        return g;
    }
};
