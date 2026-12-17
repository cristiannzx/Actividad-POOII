#include "Entidades.h"
#include <cmath>

EntidadGPS::EntidadGPS(int c, const QString &n, Ubicacion u)
    : codigo(c), nombre(n), ubicacion(u) {}
bool EntidadGPS::ubicacionValida() const {
    return std::abs(ubicacion.getLatitud()) <= 90 && std::abs(ubicacion.getLongitud()) <= 180;
}
double EntidadGPS::distanciaA(const Ubicacion &otra) const {
    return ubicacion.distanciaKm(otra);
}
Cliente::Cliente(int c, const QString &n, Ubicacion u, const QString &d)
    : EntidadGPS(c,n,u), direccion(d) {}
Negocio::Negocio(int c, const QString &n, Ubicacion u, const QString &t)
    : EntidadGPS(c,n,u), tipo(t) {}
bool Negocio::datosValidos() const {
    return !getNombre().trimmed().isEmpty() && !tipo.trimmed().isEmpty() && ubicacionValida();
}
double Negocio::distanciaAlCliente(const Cliente &cliente) const {
    return distanciaA(cliente.getUbicacion());
}
qint64 Negocio::tarifaEntrega(const Cliente &cliente) const {
    return 300 + std::llround(150 * distanciaAlCliente(cliente));
}
Mensajero::Mensajero(int c, const QString &n, Ubicacion u, const QString &v, const QString &p, bool l)
    : EntidadGPS(c,n,u), vehiculo(v), placa(p), libre(l) {}
bool Mensajero::datosValidos() const {
    return !getNombre().isEmpty() && !placa.isEmpty() && !vehiculo.isEmpty() && ubicacionValida();
}
Producto::Producto(int c, int t, const QString &n, qint64 p, int s)
    : codigo(c), tienda(t), nombre(n), precio(p), stock(s) {}
bool Producto::datosValidos() const {
    return !nombre.isEmpty() && precio > 0 && stock >= -1;
}
bool Producto::cantidadDisponible(int cantidad) const {
    return cantidad > 0 && cantidad <= 999 && (stock < 0 || stock >= cantidad);
}
qint64 Producto::importe(int cantidad) const { return precio * cantidad; }
Pedido::Pedido(int c, int cl, int n, int m, double d, qint64 e, qint64 t, Estado s)
    : codigo(c), cliente(cl), negocio(n), mensajero(m), km(d), envio(e), total(t), estado(s) {}
bool Pedido::puedeAvanzar(bool recogido) const {
    return estado == Pendiente || (estado == Preparando && recogido) || estado == EnCamino;
}
bool Pedido::avanzar(bool recogido) {
    if (!puedeAvanzar(recogido)) return false;
    estado = static_cast<Estado>(static_cast<int>(estado) + 1);
    return true;
}
