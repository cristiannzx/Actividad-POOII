#include "Mapa.h"
#include "CuadriculaMapa.h"
#include <algorithm>
#include <cmath>
Mapa::Mapa(Ubicacion a,Ubicacion b,int etapa):origen(a),destino(b),estado(etapa){
    setMinimumWidth(300);
    setFixedHeight(etapa<0?166:248);
    setCursor(etapa<0?Qt::CrossCursor:Qt::OpenHandCursor);
    auto barra=new QHBoxLayout(this);
    barra->setAlignment(Qt::AlignRight|Qt::AlignTop);
    barra->setSpacing(4);
    for(QString t:QStringList{"−","+","Centrar"}){
        auto boton=new QPushButton(t);
        boton->setStyleSheet("QPushButton{padding:4px 8px;background:#101d30;border:1px solid #516980;border-radius:7px;color:white;} QPushButton:hover{background:#38516e;}");
        boton->setCursor(Qt::PointingHandCursor);
        boton->setToolTip(t=="+"?"Acercar":t=="−"?"Alejar":"Recuperar vista");
        barra->addWidget(boton);
        connect(boton,&QPushButton::clicked,this,[this,t]{
            if(t=="Centrar")centrar();
            else ampliar(t=="+"?1.4:1/1.4,rect().center());
        });
    }
}
void Mapa::referencias(Ubicacion local,Ubicacion cliente){
    conRuta=true;conTienda=false;tienda=local;entrega=cliente;
    centrar();
}
void Mapa::referenciaTienda(Ubicacion local){
    conRuta=false;conTienda=true;tienda=local;
    centrar();
}
void Mapa::centrar(){
    zoom=1;desplazamiento={};
    if(estado<0)origen=destino;
    if(conRuta || conTienda){
        // Sin pedido solo encuadramos el mensajero y su tienda.
        const auto extremo=conRuta?entrega:tienda;
        double sur=std::min({tienda.getLatitud(),extremo.getLatitud(),destino.getLatitud()});
        double norte=std::max({tienda.getLatitud(),extremo.getLatitud(),destino.getLatitud()});
        double oeste=std::min({tienda.getLongitud(),extremo.getLongitud(),destino.getLongitud()});
        double este=std::max({tienda.getLongitud(),extremo.getLongitud(),destino.getLongitud()});
        origen=Ubicacion((sur+norte)/2,(oeste+este)/2);
        zoom=std::min({6.,.036/std::max(.0001,norte-sur),.071/std::max(.0001,este-oeste)});
    }
    update();
}
void Mapa::ampliar(double factor,QPointF centro){
    double nuevo=qBound((conRuta||conTienda)?.0001:.5,zoom*factor,(conRuta||conTienda)?32.:6.);
    QPointF pos=centro-QPointF(width()/2.,height()/2.);
    desplazamiento=pos+(desplazamiento-pos)*(nuevo/zoom);
    limitarDesplazamiento();
    zoom=nuevo;update();
}
void Mapa::limitarDesplazamiento(){
    // Evita coordenadas de dibujo desmesuradas al arrastrar o ampliar reiteradamente.
    desplazamiento.setX(qBound(-1000000.,double(desplazamiento.x()),1000000.));
    desplazamiento.setY(qBound(-1000000.,double(desplazamiento.y()),1000000.));
}
void Mapa::wheelEvent(QWheelEvent *e){
    if(e->angleDelta().y())ampliar(e->angleDelta().y()>0?1.2:1/1.2,e->position());
    e->accept();
}
void Mapa::mousePressEvent(QMouseEvent *e){
    pulsado=anterior=e->pos();arrastre=false;
}
void Mapa::mouseMoveEvent(QMouseEvent *e){
    if(!(e->buttons()&Qt::LeftButton))return;
    if((e->pos()-pulsado).manhattanLength()>4)arrastre=true;
    if(arrastre){
        setCursor(Qt::ClosedHandCursor);
        desplazamiento+=e->pos()-anterior;
        limitarDesplazamiento();
        anterior=e->pos();update();
    }
}
void Mapa::mouseReleaseEvent(QMouseEvent *e){
    setCursor(estado==-1?Qt::CrossCursor:Qt::OpenHandCursor);
    if(arrastre||!elegir||e->button()!=Qt::LeftButton)return;
    QPointF pos=(QPointF(e->pos())-QPointF(width()/2.,height()/2.)-desplazamiento)/zoom;
    elegir(qBound(-90.,origen.getLatitud()-pos.y()/height()*.06,90.),
           qBound(-180.,origen.getLongitud()+pos.x()/width()*.10,180.));
}
void Mapa::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    int w = width(), h = height();
    QPainterPath clip;
    clip.addRoundedRect(rect(), 14, 14);
    p.setClipPath(clip);
    p.fillRect(rect(), QColor("#364956"));
    p.save();
    QPointF centro=QPointF(w/2.,h/2.)+desplazamiento;
    p.translate(centro);
    p.scale(zoom,zoom);
    p.save();
    p.rotate(-13);
    p.setPen(Qt::NoPen);
    bool invertible=false;
    const auto inversa=p.transform().inverted(&invertible);
    const QRectF visible=inversa.mapRect(QRectF(rect()));
    const auto g=invertible ? CuadriculaMapa::calcular(visible.left(),visible.top(),
        visible.right(),visible.bottom(),zoom) : CuadriculaMapa{};
    // Como máximo 520 manzanas. Los edificios solo aparecen en niveles cercanos.
    const double margenX=g.pasoX*(6./80.), margenY=g.pasoY*(6./46.);
    for(int i=0;i<g.columnas;++i){
        const double x=g.x+i*g.pasoX;
        for(int j=0;j<g.filas;++j){
            const double y=g.y+j*g.pasoY;
            const bool parque=std::fmod(std::abs(std::round(x/g.pasoX)+std::round(y/g.pasoY)),7.)==0.;
            p.setBrush(QColor(parque ? "#23534d" : "#20323e"));
            p.drawRoundedRect(QRectF(x,y,g.pasoX-margenX,g.pasoY-margenY),g.pasoX/16.,g.pasoY/9.2);
            if(g.detalles){
                p.setBrush(QColor("#293e48"));
                p.drawRoundedRect(QRectF(x+6,y+5,26,28),3,3);
                p.drawRoundedRect(QRectF(x+36,y+5,31,15),3,3);
            }
        }
    }
    // Los ejes del plano son decorativos y no representan calles reales.
    if(g.columnas && g.filas){
        p.setPen(QPen(QColor("#526674"),std::max(10.,1.5/zoom)));
        if(visible.top()<=32 && visible.bottom()>=32)
            p.drawLine(QPointF(visible.left(),32),QPointF(visible.right(),32));
        if(visible.left()<=86 && visible.right()>=86)
            p.drawLine(QPointF(86,visible.top()),QPointF(86,visible.bottom()));
    }
    p.restore();
    p.translate(-w/2.,-h/2.);
    QPainterPath lago;
    lago.moveTo(w * .84, h);
    lago.cubicTo(w * .97, h * .56, w * .82, h * .51, w, 8);
    lago.lineTo(w, h);
    if(p.transform().mapRect(lago.boundingRect()).intersects(QRectF(rect())))
        p.fillPath(lago, QColor("#175177"));
    p.restore();
    if(estado==4)return;
    auto pin = [&](QPointF z, QString color, QString label, bool abajo=false) {
        if(!QRectF(rect()).contains(z))return;
        p.setPen(QPen(Qt::white, 3));
        p.setBrush(QColor(color));
        p.drawEllipse(z, 8, 8);
        double x = qBound(4., z.x() - 43, w - 90.);
        double y = (abajo && z.y()+38<h) || z.y()<50 ? z.y()+14 : z.y()-40;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#0b1526"));
        p.drawRoundedRect(QRectF(x, y, 86, 24), 7, 7);
        p.setPen(Qt::white);
        p.drawText(QRectF(x, y, 86, 24), Qt::AlignCenter, label);
    };
    double dy = origen.getLatitud() - destino.getLatitud(), dx = destino.getLongitud() - origen.getLongitud();
    if (estado < 0) {
        QPointF z=centro+QPointF(dx*w/.10,dy*h/.06)*zoom;
        if(conTienda){
            QPointF a=centro+QPointF((tienda.getLongitud()-origen.getLongitud())*w/.10,
                (origen.getLatitud()-tienda.getLatitud())*h/.06)*zoom;
            pin(a,"#63e5bc","Tienda");
            if(QRectF(rect()).contains(z) && QLineF(a,z).length()<12){
                // Si coinciden, el aro amarillo conserva visibles ambas posiciones.
                p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor("#ffd265"),4));p.drawEllipse(z,14,14);
                return;
            }
            if(QRectF(rect()).contains(z))pin(z,"#ffd265",etiquetaActual,true);
            else {p.setPen(Qt::white);p.drawText(rect(),Qt::AlignCenter,"Pulsa Centrar para ver tu posición");}
            return;
        }
        if(conRuta){
            auto punto=[&](Ubicacion u){
                return centro+QPointF((u.getLongitud()-origen.getLongitud())*w/.10,
                        (origen.getLatitud()-u.getLatitud())*h/.06)*zoom;
            };
            auto a=punto(tienda),b=punto(entrega);
            p.setPen(QPen(QColor("#ffab66"),3,Qt::DashLine));p.drawLine(a,b);
            pin(a,"#63e5bc","Tienda");pin(b,"#ff6776","Entrega");
            if(QRectF(rect()).contains(z) && (QLineF(a,z).length()<12 || QLineF(b,z).length()<12)){
                p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor("#ffd265"),4));p.drawEllipse(z,14,14);
                return;
            }
        }
        if (QRectF(rect()).contains(z))
            pin(z, estado==-2?"#ff6776":conRuta?"#ffd265":"#ff9144", estado==-2?"Entrega":etiquetaActual);
        else {
            p.setPen(Qt::white);
            p.drawText(rect(), Qt::AlignCenter, "Pulsa Centrar para ver el punto");
        }
        return;
    }
    dx *= std::cos(origen.getLatitud() * 0.01745329252);
    double scale = std::min((w - 134) / std::max(std::abs(dx), 1e-10), (h - 166) / std::max(std::abs(dy), 1e-10));
    scale*=zoom;
    QPointF delta(dx * scale / 2, dy * scale / 2), a = centro - delta, b = centro + delta;
    if (QLineF(a, b).length() < 1) {
        pin(a, "#ff9240", "Ambos");
        return;
    }
    p.setPen(QPen(QColor("#142536"), 10));
    p.drawLine(a, b);
    p.setPen(QPen(QColor(estado==3?"#41d6a1":"#ffa152"), 5));
    p.drawLine(a, b);
    pin(a, "#36cf99", "Tienda");
    pin(b, "#ff646a", estado==3?"Entregado":"Entrega");
}
