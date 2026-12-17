#pragma once
#include <QtWidgets>
#include "Ubicacion.h"
class Mapa: public QWidget {
    Ubicacion origen, destino;
    int estado;
    bool conRuta=false, conTienda=false;
    Ubicacion tienda,entrega;
    QString etiquetaActual="GPS";
protected:
    double zoom=1;
    QPointF desplazamiento;
private:
    QPoint pulsado, anterior;
    bool arrastre=false;
    void ampliar(double factor,QPointF centro);
    void centrar();
    void limitarDesplazamiento();
public:
    Mapa(Ubicacion origen, Ubicacion destino, int etapa);
    void referencias(Ubicacion local,Ubicacion cliente);
    void referenciaTienda(Ubicacion local);
    void setEtiquetaActual(const QString &etiqueta){ etiquetaActual=etiqueta; update(); }
    std::function<void(double,double)> elegir;
    void marcar(Ubicacion punto) {destino=punto;update();}
protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
};
