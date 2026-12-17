#pragma once
#include "Base.h"
#include <map>
#include <algorithm>
#include "CarritoBin.h"
struct Cotizacion {
    int tienda = 0;
    qint64 subtotal = 0, envio = 0;
    double km = 0;
    Filas productos;
    Carrito cantidades;
    Ubicacion origen, destino;
};
struct Registro {
    QString rol, nombre, correo, clave, telefono, direccion, negocio, tipo;
    Ubicacion punto;
    QByteArray foto = {};
};
class Sistema {
    Base base;
    int id = 0;
    bool vendedor = false, repartidor = false;
    void crearAcceso(int codigo,QString correo,QString clave);
    void validarRepartidor() const;
    Carrito carrito;
    QByteArray huella;
    QString aviso;
    void migrarJson(QByteArray json);
    void retirarBorrador();
    void exigirPedidoPropio(int codigo) const;
public:
    explicit Sistema(QString ruta): base(ruta) {}
    int usuarioId() const { return id; }
    bool esVendedor() const { return vendedor; }
    const Carrito &itemsCarrito() const { return carrito; }
    QString rutaBase() const;
    Fila perfil() const;
    QString firmaCambios(bool flotaOCarrito) const;
    Fila fichaNegocio(int codigo) const;
    Fila miNegocioReparto() const;
    Filas directorio() const;
    Filas catalogo(int negocio = 0) const;
    Filas retirados() const;
    Fila fichaProducto(int codigo) const;
    Filas eventosPedido(int codigo) const;
    Filas detallePedido(int codigo) const;
    Filas clientesNegocio() const;
#ifdef DELIVERY_PRUEBAS
    // Acceso exclusivamente para preparar escenarios de prueba aislados.
    Base &basePruebas() { return base; }
#endif
    void registrar(Registro r);
    void ingresar(QString correo, QString clave);
    void salir();
    bool puedeReactivarRegistro(QString placa, QString correo) const;
    void mensajero(QString nombre, QString vehiculo, QString placa, Ubicacion p,QString correo,QString clave,bool reactivar=false);
    bool esMensajero() const {return repartidor;}
    void habilitar(int codigo,QString correo,QString clave);
    void entrarMensajero(QString correo,QString clave);
    void ubicar(Ubicacion punto);
    void avanzar(int pedido,int estadoEsperado,bool recogido);
    Filas flota(int negocio,bool soloLibres=false) const;
    Fila cercano(const Filas &libres,Ubicacion origen) const;
    void cambiarActivo(int codigo,bool activo);
    void producto(QString nombre, int precio, int stock, QByteArray foto);
    void reponer(int codigo, int unidades);
    void agregar(int codigo, int cambio);
    Cotizacion cotizar(const Carrito &items) const;
    int confirmar(const Cotizacion &vista,int propuesto=0);

    void fotoNegocio(QByteArray foto);
    void cancelarCompra();
    void guardarCarrito();
    Filas pedidos() const;
    QByteArray serializar() const;
    void restaurar(QByteArray datos);
    QString rutaCarrito() const;
    QString mensaje() const {return aviso;}
    void serializarArchivo(QString ruta) const;
    void deserializarArchivo(QString ruta);
    void ejemplos(QString clave);
};
inline const QStringList estados = {"Pendiente", "Preparando", "En camino", "Entregado"};
