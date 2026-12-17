#include "CuadriculaMapa.h"
#include <cassert>
#include <iostream>
#include <random>
#include <limits>

int main() {
    std::mt19937 rng(2026);
    std::uniform_real_distribution<double> logZoom(-4.,std::log10(32.));
    std::uniform_real_distribution<double> pan(-1000000.,1000000.);
    std::uniform_real_distribution<double> dimension(1.,7680.);
    int maxCeldas=0;
    for(int i=0;i<100000;++i){
        const double z=std::pow(10.,logZoom(rng));
        const double x=pan(rng)/z,y=pan(rng)/z;
        const double derecha=x+dimension(rng)/z,abajo=y+dimension(rng)/z;
        auto g=CuadriculaMapa::calcular(x,y,derecha,abajo,z);
        assert(g.columnas>0 && g.filas>0);
        assert(g.columnas<=CuadriculaMapa::MaxColumnas && g.filas<=CuadriculaMapa::MaxFilas);
        assert(g.x<=x && g.y<=y);
        assert(g.x+g.columnas*g.pasoX>=derecha && g.y+g.filas*g.pasoY>=abajo);
        maxCeldas=std::max(maxCeldas,g.columnas*g.filas);
    }
    assert(CuadriculaMapa::calcular(-100,-100,100,100,1).detalles);
    assert(!CuadriculaMapa::calcular(-1e7,-1e7,1e7,1e7,.0001).detalles);
    assert(CuadriculaMapa::calcular(0,0,100,100,0).columnas==0);
    assert(CuadriculaMapa::calcular(0,0,std::numeric_limits<double>::infinity(),100,1).columnas==0);
    std::cout << "OK: 100000 escenarios; maximo observado " << maxCeldas << " manzanas (limite 520)\n";
}
