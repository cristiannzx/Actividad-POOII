#include "Flota.h"
#include "Tiempos.h"
#include <cmath>
#include <algorithm>

Ubicacion Marcador::posicion() const {return salida;}
MapaFlota::MapaFlota(Ubicacion origen,Ubicacion destino,bool verEntrega)
    :Mapa(origen,destino,4),tienda(origen),entrega(destino),conEntrega(verEntrega){
    setFixedHeight(282);
}
void MapaFlota::retirar(QString nombre,qint64 fin){
    finPedido=fin;
    nombreRetirada=nombre;
    if(!relojRetirada){
        relojRetirada=new QTimer(this);
        connect(relojRetirada,&QTimer::timeout,this,[this]{
            if(QDateTime::currentMSecsSinceEpoch()-finPedido>=Tiempos::retirada)
                relojRetirada->stop();
            update();
        });
    }
    if(QDateTime::currentMSecsSinceEpoch()-finPedido<Tiempos::retirada)
        relojRetirada->start(40);
    else relojRetirada->stop();
    update();
}
void MapaFlota::incluir(const Marcador &m){
    puntos.push_back(m);
    update();
}
void MapaFlota::paintEvent(QPaintEvent *evento){
    Mapa::paintEvent(evento);
    QPainter p(this);
    QPainterPath clip;
    clip.addRoundedRect(rect(),14,14);
    p.setClipPath(clip);
    p.setRenderHint(QPainter::Antialiasing);
    double cosLat=std::cos(tienda.getLatitud()*0.01745329252);
    auto relativo=[&](Ubicacion u){
        return QPointF((u.getLongitud()-tienda.getLongitud())*cosLat,tienda.getLatitud()-u.getLatitud());
    };
    double izq=0,der=0,arriba=0,abajo=0;
    auto incluirPunto=[&](Ubicacion u){
        auto z=relativo(u);
        izq=std::min(izq,double(z.x()));der=std::max(der,double(z.x()));
        arriba=std::min(arriba,double(z.y()));abajo=std::max(abajo,double(z.y()));
    };
    if(conEntrega)incluirPunto(entrega);
    for(const auto &m:puntos){
        incluirPunto(m.salida);
        if(!m.libre){incluirPunto(m.tienda);incluirPunto(m.entrega);}
    }
    double escala=zoom*std::min((width()-170)/std::max(der-izq,0.0001),
                                (height()-126)/std::max(abajo-arriba,0.0001));
    QPointF centro=QPointF(width()/2.,height()/2.)+desplazamiento;
    auto proyectar=[&](Ubicacion u){
        return centro+(relativo(u)-QPointF((izq+der)/2,(arriba+abajo)/2))*escala;
    };
    auto linea=[&](QPointF a,QPointF b,QString color,int ancho,Qt::PenStyle tipo){
        p.setPen(QPen(QColor(color),ancho,tipo,Qt::RoundCap));p.drawLine(a,b);
    };
    auto origen=proyectar(tienda),fin=proyectar(entrega);
    if(conEntrega && !finPedido){
        QPointF desde=origen;
        for(const auto &m:puntos)if(!m.libre && m.etapa==2){
            desde=proyectar(m.posicion());
            linea(origen,desde,"#63e5bc",4,Qt::SolidLine);
        }
        linea(desde,fin,"#162332",8,Qt::SolidLine);
        linea(desde,fin,"#ff9e53",4,Qt::SolidLine);
    }
    // Si dos coordenadas coinciden, se desplaza solo el símbolo en pantalla.
    QList<QPointF> centros;
    QList<QRectF> etiquetas;
    QList<QRectF> usados{QRectF(width()-180,0,180,46)};
    auto pin=[&](QPointF z,QString etiqueta,QString color){
        if(!QRectF(rect()).contains(z))return;
        QPointF real=z;
        auto ocupado=[&](QPointF candidato){
            for(auto otro:centros)if(QLineF(candidato,otro).length()<21)return true;
            for(auto caja:etiquetas)if(caja.adjusted(-9,-9,9,9).contains(candidato))return true;
            return false;
        };
        if(ocupado(real)){
            for(int k=0;k<48;k++){
                double angulo=k*0.78539816339;
                QPointF otro=real+(24.+17.*(k/8))*QPointF(std::cos(angulo),std::sin(angulo));
                if(rect().adjusted(10,10,-10,-10).contains(otro.toPoint())&&!ocupado(otro)){
                    z=otro;break;
                }
            }
        }
        centros.append(z);
        usados.append(QRectF(z.x()-10,z.y()-10,20,20));
        QString nombre=p.fontMetrics().elidedText(etiqueta,Qt::ElideRight,128);
        double ancho=p.fontMetrics().horizontalAdvance(nombre)+26;
        for(int k=0;k<18;k++){
            double dy=(k%2?1:-1)*(29+(k/6)*31);
            double dx=((k/2)%3==0?0:((k/2)%3==1?1:-1))*(ancho+7);
            QRectF caja(qBound(5.,z.x()-ancho/2+dx,width()-ancho-5.),z.y()+dy-13,ancho,26);
            if(caja.top()<4||caja.bottom()>height()-4)continue;
            bool choca=false;
            for(auto otra:usados)if(otra.intersects(caja.adjusted(-2,-2,2,2)))choca=true;
            if(choca)continue;
            usados.append(caja);etiquetas.append(caja);
            linea(z,caja.center(),color,1,Qt::SolidLine);
            p.setPen(QPen(QColor(color),1));p.setBrush(QColor("#0e192c"));p.drawRoundedRect(caja,8,8);
            p.setPen(Qt::white);p.drawText(caja,Qt::AlignCenter,nombre);break;
        }
        p.setBrush(QColor(color));p.setPen(QPen(Qt::white,2));p.drawEllipse(z,7,7);
    };
    if(conEntrega)pin(fin,"Entrega","#ff6776");
    if(finPedido){
        double avance=(QDateTime::currentMSecsSinceEpoch()-finPedido)/double(Tiempos::retirada);
        if(avance<1)pin(fin+(origen-fin)*avance,nombreRetirada,"#f5c149");
        return;
    }
    pin(origen,"Tienda","#ffac61");
    for(const auto &m:puntos)
        pin(proyectar(m.posicion()),m.nombre,m.libre?(m.destacado?"#30d9a0":"#77bbff"):"#f5c149");
}
