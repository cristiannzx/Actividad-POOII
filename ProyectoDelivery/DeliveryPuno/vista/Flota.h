#pragma once
#include "Mapa.h"
#include "Base.h"

// Posiciones GPS de salida, recogida y entrega de cada conductor.
struct Marcador {
    QString nombre;
    Ubicacion salida, tienda, entrega;
    bool libre=true;
    bool destacado=false;
    int etapa=0;
    Ubicacion posicion() const;
};

class MapaFlota:public Mapa {
    Ubicacion tienda, entrega;
    bool conEntrega;
    qint64 finPedido=0;
    QTimer *relojRetirada=nullptr;
    QString nombreRetirada;
    std::vector<Marcador> puntos;
protected:
    void paintEvent(QPaintEvent *evento) override;
public:
    MapaFlota(Ubicacion origen,Ubicacion destino,bool verEntrega);
    void retirar(QString nombre,qint64 fin);
    void incluir(const Marcador &m);
};
