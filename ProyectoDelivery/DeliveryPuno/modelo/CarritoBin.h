#pragma once
#include <QtCore>
#include <map>
using Carrito = std::map<int,int>;

// Formato DPBN 1. Todos los números son de tamaño fijo y orden big endian.
class CarritoBin {
public:
    static QByteArray codificar(int cliente,const QByteArray &huella,const Carrito &items);
    static Carrito decodificar(const QByteArray &datos,int cliente,const QByteArray &huella);
    static void escribir(QString ruta,const QByteArray &datos);
    static QByteArray leer(QString ruta);
};
