#pragma once
#include <QtWidgets>
#include "Sistema.h"
class MainWindow: public QMainWindow {
    Sistema &s;
    QVBoxLayout *pagina = nullptr;
    QString actual, firma;
    int tienda = 0;
    int pedidoElegido = 0;
    QPointer<QWidget> planoInicio;
    void resizeEvent(QResizeEvent *evento) override;
    void inicioCliente(const Fila &yo);
    QString firmaPedidos();
    void directorio();
    void negocio(int codigo, bool editar);
    void reloj();
    void acceso(bool registro = false,bool reparto=false);
    void resumenCompra();
    void bandeja(const Fila &yo);
    QPointer<QScrollArea> lateral;
    QPointer<QPushButton> menuCarrito;
    void catalogo();
    void cesta();
    void pedidos(bool historial);
    void seguimiento(Fila f);
    void detallePedido(QVBoxLayout *l,const Fila &f);
    void repartidores();
    void nuevoProducto();
    void cuenta();
    void archivos();
public:
    explicit MainWindow(Sistema &sistema);
    void mostrar(QString seccion = "Inicio");
};
