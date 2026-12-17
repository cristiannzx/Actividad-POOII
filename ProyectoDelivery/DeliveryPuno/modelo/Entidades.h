#pragma once
#include <QString>
#include <QtGlobal>
#include "Ubicacion.h"

// Modelo de dominio: las entidades no dependen de SQLite ni de Qt Widgets.
// La ubicación y la identidad se reutilizan por herencia.
class EntidadGPS {
    int codigo;
    QString nombre;
    Ubicacion ubicacion;
public:
    EntidadGPS(int codigo, const QString &nombre, Ubicacion ubicacion);
    int getId() const { return codigo; }
    const QString &getNombre() const { return nombre; }
    const Ubicacion &getUbicacion() const { return ubicacion; }
    bool ubicacionValida() const;
    double distanciaA(const Ubicacion &otra) const;
};

class Cliente : public EntidadGPS {
    QString direccion;
public:
    Cliente(int codigo, const QString &nombre, Ubicacion ubicacion, const QString &direccion);
    const QString &getDireccion() const { return direccion; }
};

class Negocio : public EntidadGPS {
    QString tipo;
public:
    Negocio(int codigo, const QString &nombre, Ubicacion ubicacion, const QString &tipo);
    const QString &getTipo() const { return tipo; }
    bool datosValidos() const;
    double distanciaAlCliente(const Cliente &cliente) const;
    qint64 tarifaEntrega(const Cliente &cliente) const;
};

class Mensajero : public EntidadGPS {
    QString vehiculo, placa;
    bool libre;
public:
    Mensajero(int codigo, const QString &nombre, Ubicacion ubicacion,
              const QString &vehiculo, const QString &placa, bool libre);
    const QString &getVehiculo() const { return vehiculo; }
    const QString &getPlaca() const { return placa; }
    bool estaLibre() const { return libre; }
    bool datosValidos() const;
};

class Producto {
    int codigo, tienda;
    QString nombre;
    qint64 precio; // céntimos
    int stock; // -1: sin límite
public:
    Producto(int codigo, int tienda, const QString &nombre, qint64 precio, int stock);
    int getId() const { return codigo; }
    int getTienda() const { return tienda; }
    const QString &getNombre() const { return nombre; }
    qint64 getPrecio() const { return precio; }
    int getStock() const { return stock; }
    bool datosValidos() const;
    bool cantidadDisponible(int cantidad) const;
    qint64 importe(int cantidad) const;
};

class Pedido {
public:
    enum Estado { Pendiente=0, Preparando=1, EnCamino=2, Entregado=3 };
private:
    int codigo, cliente, negocio, mensajero;
    double km;
    qint64 envio, total;
    Estado estado;
public:
    Pedido(int codigo, int cliente, int negocio, int mensajero,
           double km, qint64 envio, qint64 total, Estado estado=Pendiente);
    int getId() const { return codigo; }
    int getCliente() const { return cliente; }
    int getNegocio() const { return negocio; }
    int getMensajero() const { return mensajero; }
    double getKm() const { return km; }
    qint64 getEnvio() const { return envio; }
    qint64 getTotal() const { return total; }
    Estado getEstado() const { return estado; }
    bool puedeAvanzar(bool recogido) const;
    bool avanzar(bool recogido);
};
