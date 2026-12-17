#include "mainwindow.h"
#include "Mapa.h"
#include "Flota.h"
#include "Tiempos.h"
#include <cmath>

namespace {
using Accion = std::function<void()>;
QString dinero(qint64 centimos) {
    return "S/ " + QString::number(centimos / 100., 'f', 2);
}
QString dato(const Fila &f, const char *campo) {
    return f.value(campo).toString();
}
void margen(QLayout *l, int n) {
    l->setContentsMargins(n, n, n, n);
    l->setSpacing(12);
}
QLabel *texto(QBoxLayout *l, QString t, QString tipo = "", int peso = 0) {
    auto x = new QLabel(t);
    x->setTextFormat(Qt::PlainText);
    x->setObjectName(tipo);
    x->setWordWrap(true);
    l->addWidget(x, peso);
    return x;
}
QPushButton *boton(QBoxLayout *l, QString t, Accion accion, QString tipo = "") {
    auto b = new QPushButton(t);
    b->setObjectName(tipo);
    b->setCursor(Qt::PointingHandCursor);
    QObject::connect(b, &QPushButton::clicked, b, [accion, b] {
        try {
            accion();
        } catch (const QString &msg) {
            QMessageBox::warning(b, "Delivery Puno", msg)
            ;
        }
    });
    l->addWidget(b);
    return b;
}
QHBoxLayout *fila(QBoxLayout *padre) {
    auto l = new QHBoxLayout;
    padre->addLayout(l);
    l->setSpacing(10);
    return l;
}
QVBoxLayout *caja(QBoxLayout *padre, int peso = 0, QString tipo = "panel") {
    auto w = new QFrame;
    w->setObjectName(tipo);
    auto l = new QVBoxLayout(w);
    margen(l, 18);
    padre->addWidget(w, peso);
    return l;
}
QLineEdit *campo(QBoxLayout *l, QString pista) {
    auto e = new QLineEdit;
    e->setPlaceholderText(pista);
    e->setMaxLength(100);
    e->setAccessibleName(pista);
    l->addWidget(e);
    return e;
}
class Imagen: public QWidget {
    QPixmap foto;
public:
    Imagen(QBoxLayout *padre, int alto, QByteArray bytes = {}) {
        foto.loadFromData(bytes);
        setFixedHeight(alto);
        padre->addWidget(this);
    }
    void paintEvent(QPaintEvent *)override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        QPainterPath path;
        path.addRoundedRect(rect(), 12, 12);
        p.setClipPath(path);
        QSize tam = foto.size().scaled(size(), Qt::KeepAspectRatioByExpanding);
        p.drawPixmap((width() - tam.width()) / 2, (height() - tam.height()) / 2, tam.width(), tam.height(), foto);
    }
};
QByteArray elegirImagen(QWidget *padre) {
    QString ruta=QFileDialog::getOpenFileName(padre,"Imagen del negocio",{},"Fotos (*.png *.jpg *.jpeg)");
    if(ruta.isEmpty())return {};
    QImageReader lector(ruta);
    lector.setAutoTransform(true);
    QImage img=lector.read();
    exigir(!img.isNull(),"No se pudo leer la imagen.");
    if(img.width()>1400||img.height()>900)img=img.scaled(1400,900,Qt::KeepAspectRatio,Qt::SmoothTransformation);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    exigir(buffer.open(QIODevice::WriteOnly), "No se pudo preparar la imagen.");
    exigir(img.save(&buffer,"PNG"),"No se pudo preparar la imagen.");
    return bytes;
}
using Punto = std::function<Ubicacion()>;
Punto selector(QBoxLayout *l,Ubicacion centro={-15.84,-70.025}) {
    texto(l,"GPS simulado   ·   Haz clic para marcar o arrastra para mover.","gris");
    auto m=new Mapa(centro,centro,-1);
    m->setObjectName("selectorGPS");
    l->addWidget(m);
    auto h=fila(l);
    auto coord=[&](QString titulo, double inicial){
        auto columna=new QVBoxLayout;
        h->addLayout(columna,1);
        columna->setSpacing(3);
        texto(columna,titulo,"gris");
        auto e=campo(columna,titulo);
        e->setObjectName("gps");
        e->setText(QString::number(inicial,'f',6));
        e->setFixedHeight(36);
        e->setMaxLength(16);
        e->setAlignment(Qt::AlignCenter);
        return e;
    };
    auto lat=coord("Latitud",centro.getLatitud()), lon=coord("Longitud",centro.getLongitud());
    Punto punto=[=]{
        bool ok1,ok2;
        double a=lat->text().replace(',','.').toDouble(&ok1);
        double b=lon->text().replace(',','.').toDouble(&ok2);
        exigir(ok1&&ok2&&std::abs(a)<=90&&std::abs(b)<=180,"Revisa latitud (−90 a 90) y longitud (−180 a 180).");
        return Ubicacion(a,b);
    };
    m->elegir=[=](double a,double b){
        lat->setText(QString::number(a,'f',6));
        lon->setText(QString::number(b,'f',6));
        m->marcar(punto());
    };
    for(auto e:{lat,lon})
        QObject::connect(e,&QLineEdit::textEdited,m,[=]{
            try {m->marcar(punto());} catch(const QString &) {}
        });
    return punto;
}
QVBoxLayout *contenido(QBoxLayout *padre) {
    auto area = new QScrollArea;
    area->setWidgetResizable(true);
    auto w = new QWidget;
    w->setObjectName("fondo");
    area->setWidget(w);
    padre->addWidget(area, 1);
    auto l = new QVBoxLayout(w);
    margen(l, 24);
    l->setSpacing(16);
    l->setAlignment(Qt::AlignTop);
    return l;
}
}
MainWindow::MainWindow(Sistema &sistema): s(sistema) {
    QFile tema(":/vista/estilo.qss");
    if (tema.open(QIODevice::ReadOnly))
        qApp->setStyleSheet(QString::fromUtf8(tema.readAll()));
    else
        qWarning() << "No se pudo leer el estilo" << tema.errorString();
    setWindowTitle("Delivery Puno");
    resize(1110, 780);
    setMinimumSize(830, 570);
    acceso();
    auto pulso=new QTimer(this);
    connect(pulso,&QTimer::timeout,this,&MainWindow::reloj);
    pulso->start(500);
}
QString MainWindow::firmaPedidos(){
    return s.firmaCambios(actual=="Mensajeros" || actual=="Carrito");
}
void MainWindow::reloj(){
    try {
        if(!s.usuarioId()||QApplication::activeModalWidget()||QApplication::activePopupWidget())return;
        if(actual!="Inicio"&&actual!="Historial"&&actual!="Mensajeros"&&actual!="Carrito")return;
        if(firmaPedidos()==firma)return;
        if(s.esMensajero()){
            try{s.perfil();}catch(const QString &){s.salir();acceso();return;}
        }
        auto scroll=centralWidget()->findChild<QScrollArea *>();
        int valor=scroll?scroll->verticalScrollBar()->value():0;
        auto filtro=centralWidget()->findChild<QLineEdit *>("busqueda");
        auto combo=centralWidget()->findChild<QComboBox*>();
        QString rubro=combo?combo->currentText():QString();
        QString busqueda=filtro?filtro->text():QString();
        bool activo=filtro&&filtro->hasFocus();
        mostrar(actual);
        auto filtroRubro=centralWidget()->findChild<QComboBox*>();
        if(filtroRubro && actual!="Inicio")filtroRubro->setCurrentText(rubro);
        auto nuevo=centralWidget()->findChild<QLineEdit *>("busqueda");
        if(nuevo){nuevo->setText(busqueda);if(activo)nuevo->setFocus();}
        auto area=centralWidget()->findChild<QScrollArea *>();
        if(area)QTimer::singleShot(0,area,[area,valor]{area->verticalScrollBar()->setValue(valor);});
    } catch(const QString &msg) {statusBar()->showMessage(msg,4000);}
}
void MainWindow::acceso(bool registro,bool reparto) {
    statusBar()->clearMessage();statusBar()->hide();
    tienda=0;pedidoElegido=0;actual.clear();
    auto w = new QWidget;
    setCentralWidget(w);
    auto raiz = new QHBoxLayout(w);
    margen(raiz, 0);
    auto l = contenido(raiz);
    l->addStretch();
    auto h = fila(l);
    h->addStretch();
    auto portada = caja(h, 4, "lateral");
    portada->parentWidget()->setMaximumWidth(500);
    texto(portada, "DELIVERY   /   PUNO", "marca");
    portada->addStretch();
    QString carpeta=QFileInfo(s.rutaBase()).absolutePath();
    QPixmap logo(carpeta+"/logo.png");
    if(logo.isNull())logo.load(QCoreApplication::applicationDirPath()+"/logo.png");
    auto marca=texto(portada,"DP","sigla");
    marca->setFixedHeight(174);
    marca->setAlignment(Qt::AlignCenter);
    if(!logo.isNull()){
        marca->setStyleSheet("background:transparent;");
        marca->setPixmap(logo.scaled(250,160,Qt::KeepAspectRatio,Qt::SmoothTransformation));
    }else marca->setStyleSheet("font-size:68px; color:#ffab66; background:#1b3049;border-radius:20px;");
    texto(portada,"Tu ciudad, más cerca.","titulo");
    texto(portada,"Encuentra negocios en Puno y sigue tu pedido desde la tienda hasta tu puerta.","gris");
    portada->addStretch();
    if(QFileInfo(s.rutaBase()).fileName()=="Practica.db")
        texto(portada,"Práctica temporal   ·   Clave  Practica2026\\ntienda@demo.test   ·   cliente@demo.test\\neva@demo.test   ·   leo@demo.test","amarillo");
    else texto(portada, "●   SQLite conectado", "menta");
    auto form = caja(h, 5);
    form->parentWidget()->setMaximumWidth(540);
    form->parentWidget()->setMinimumWidth(412);
    if (registro) form->setSpacing(6);
    form->addStretch();
    texto(form, registro ? "Crea tu cuenta" : reparto?"Acceso de mensajeros":"¡Bienvenido!", "titulo");
    if (!registro) {
        texto(form, reparto?"Usa las credenciales que te dio tu negocio.":"Inicia sesión como cliente o vendedor.", "gris");
        texto(form, "Correo electrónico");
        auto correo = campo(form, "nombre@correo.com");
        texto(form, "Contraseña");
        auto clave = campo(form, "Tu contraseña");
        clave->setEchoMode(QLineEdit::Password);
        auto entrar = boton(form, "Iniciar sesión", [ = ] {if(reparto)s.entrarMensajero(correo->text(),clave->text());else s.ingresar(correo->text().trimmed(), clave->text()); mostrar();}, "primario");
        connect(clave, &QLineEdit::returnPressed, entrar, &QPushButton::click);
        if(reparto)boton(form,"Volver",[this]{acceso();});
        else {
            boton(form,"Crear cuenta",[this]{acceso(true);});
            boton(form,"Soy mensajero",[this]{acceso(false,true);});
        }
    } else {
        auto rol = new QComboBox;
        rol->addItems({"Cliente", "Vendedor"});
        form->addWidget(rol);
        auto datosLocal=fila(form);
        auto negocio = campo(datosLocal, "Nombre del negocio"), tipo = campo(datosLocal, "Rubro del negocio");
        negocio->hide();
        tipo->hide();
        connect(rol, QOverload<int>::of(&QComboBox::currentIndexChanged), rol, [ = ](int i) {
            negocio->setVisible(i);
            tipo->setVisible(i);
        });
        auto contacto=fila(form);
        auto nombre=campo(contacto, "Nombre y apellidos"), tel=campo(contacto,"Teléfono de contacto");
        auto correo=campo(form,"Correo electrónico"), clave=campo(form,"Contraseña · mínimo 8 caracteres");
        clave->setEchoMode(QLineEdit::Password);
        auto dir=campo(form,"Dirección de entrega");
        auto fotos=fila(form);
        auto imagen=new QPushButton("Añadir imagen del negocio (opcional)");
        fotos->addWidget(imagen,1);
        imagen->hide();
        auto quitar=new QPushButton("Quitar");
        fotos->addWidget(quitar);
        quitar->hide();
        connect(imagen,&QPushButton::clicked,imagen,[=]{
            try {
                QByteArray bytes=elegirImagen(this);
                if(bytes.isEmpty())return;
                imagen->setProperty("foto",bytes);
                QPixmap mini;mini.loadFromData(bytes);
                imagen->setIcon(QIcon(mini));imagen->setIconSize(QSize(55,30));
                imagen->setText("Cambiar imagen del negocio");quitar->show();
            } catch(const QString &e){QMessageBox::warning(this,"Imagen",e);}
        });
        connect(quitar,&QPushButton::clicked,quitar,[=]{
            imagen->setProperty("foto",QByteArray());imagen->setIcon(QIcon());
            imagen->setText("Añadir imagen del negocio (opcional)");quitar->hide();
        });
        connect(rol,QOverload<int>::of(&QComboBox::currentIndexChanged),rol,[=](int i){
            imagen->setVisible(i==1);quitar->setVisible(i==1&&!imagen->property("foto").toByteArray().isEmpty());
            dir->setPlaceholderText(i?"Dirección del negocio":"Dirección de entrega");
            dir->setAccessibleName(dir->placeholderText());
            nombre->setPlaceholderText(i?"Nombre del responsable":"Nombre y apellidos");
            tel->setPlaceholderText(i?"Teléfono del negocio":"Teléfono de contacto");
        });
        auto punto = selector(form);
        auto pie = fila(form);
        boton(pie, "Volver", [this] {acceso();});
        boton(pie, "Registrarme", [ = ] {
            s.registrar({rol->currentText(), nombre->text().trimmed(), correo->text().trimmed(), clave->text(), tel->text().trimmed(), dir->text().trimmed(), negocio->text().trimmed(), tipo->text().trimmed(), punto(), imagen->property("foto").toByteArray()});
            if(reparto)s.entrarMensajero(correo->text(),clave->text());else s.ingresar(correo->text().trimmed(), clave->text()); mostrar();
        }, "primario");
    }
    form->addStretch();
    h->addStretch();
    l->addStretch();
}
void MainWindow::mostrar(QString seccion) {
    planoInicio=nullptr;
    actual = seccion;
    firma=firmaPedidos();
    auto yo = s.perfil();
    auto w = new QWidget;
    setCentralWidget(w);
    auto raiz = new QHBoxLayout(w);
    margen(raiz, 0);
    raiz->setSpacing(0);
    auto nav = caja(raiz, 0, "lateral");
    nav->parentWidget()->setFixedWidth(211);
    texto(nav, "Delivery Puno", "marca");

    nav->addSpacing(18);
    QStringList lista = {"Inicio", s.esVendedor() ? "Productos" : "Negocios",
                         s.esVendedor() ? "Mensajeros" : "Carrito", "Historial", "Mi cuenta"};
    if(s.esMensajero())lista=QStringList{"Inicio","Mi ubicación","Historial","Mi cuenta"};
    for (auto t : lista) {
        if(t=="Mi cuenta")nav->addStretch();
        QString etiqueta=t;
        if (t == "Carrito" && !s.itemsCarrito().empty()){
            int unidades=0;
            for(auto item:s.itemsCarrito())unidades+=item.second;
            etiqueta += QString("  (%1)").arg(unidades);
        }
        auto enlace=boton(nav, s.esMensajero() && t=="Inicio"?"Mis entregas":etiqueta, [ = ] {tienda=0;mostrar(t);}, (t == actual || (!s.esVendedor() && actual=="Productos" && t=="Negocios")) ? "activo" : "nav");
        if(t=="Carrito")menuCarrito=enlace;
    }
    texto(nav, dato(yo, "nombre"), "h");
    texto(nav, dato(yo, "rol"), "menta");
    boton(nav, "Cerrar sesión", [this] {
        s.salir(); acceso();
    });
    pagina = contenido(raiz);
    auto cab = fila(pagina);
    texto(cab, seccion == "Inicio" ? "Hola, " + dato(yo, "nombre").section(' ', 0, 0) : seccion, "titulo", 1);

    if(s.esMensajero()){
        if(seccion=="Historial")pedidos(true);
        else bandeja(yo);
    }else if(seccion=="Inicio"){
        if(s.esVendedor()){
            negocio(s.usuarioId(),true);
            texto(pagina,"Pedidos activos","h");
            pedidos(false);
        }else inicioCliente(yo);
    }else if(seccion=="Negocios")directorio();
    else if(seccion=="Productos"){
        catalogo();
        if(!s.esVendedor()){
            lateral=new QScrollArea;
            lateral->setWidgetResizable(true);
            lateral->setFixedWidth(304);
            lateral->setFrameShape(QFrame::NoFrame);
            raiz->addWidget(lateral);
            resumenCompra();
        }
    }
    else if(seccion=="Carrito")cesta();
    else if(seccion=="Historial")pedidos(true);
    else if (seccion == "Mensajeros")
        repartidores();
    else
        cuenta();
    pagina->addStretch();
}
void MainWindow::negocio(int codigo,bool editar){
    auto f=s.fichaNegocio(codigo);
    auto panel=caja(pagina);
    auto bytes=f.value("foto").toByteArray();
    if(!bytes.isEmpty())new Imagen(panel,156,bytes);
    auto h=fila(panel);
    auto info=new QVBoxLayout;h->addLayout(info,1);
    texto(info,dato(f,"nombre"),"titulo");
    texto(info,dato(f,"tipo")+"   ·   "+dato(f,"direccion"),"gris");
    if(editar){
        boton(h,bytes.isEmpty()?"Añadir imagen":"Cambiar imagen",[this]{
            auto b=elegirImagen(this);
            if(!b.isEmpty()){s.fotoNegocio(b);mostrar(actual);}
        });
        if(!bytes.isEmpty())boton(h,"Quitar",[this]{
            if(QMessageBox::question(this,"Imagen","¿Quitar la imagen del negocio?")==QMessageBox::Yes){
                s.fotoNegocio({});mostrar(actual);
            }
        });
    }
}
void MainWindow::directorio(){
    auto locales=s.directorio();
    auto cab=fila(pagina);
    texto(cab,"Elige un negocio","h",1);
    boton(cab,"Todos los productos",[this]{tienda=0;mostrar("Productos");});
    if(locales.empty()){texto(pagina,"Aún no hay negocios registrados.","gris");return;}
    auto filtro=campo(pagina,"Buscar por nombre, rubro o dirección…");
    filtro->setObjectName("busqueda");
    auto rubro=new QComboBox;
    rubro->addItem("Todos los rubros");
    pagina->addWidget(rubro);
    auto grid=new QGridLayout;grid->setSpacing(14);pagina->addLayout(grid);
    QList<QFrame*> tarjetas;
    for(const auto &f:locales){
        auto card=new QFrame(grid->parentWidget());
        card->setObjectName("panel");
        auto l=new QVBoxLayout(card);margen(l,14);
        QString tipo=dato(f,"tipo"),nombre=dato(f,"nombre");
        if(rubro->findText(tipo,Qt::MatchFixedString)<0)rubro->addItem(tipo);
        card->setProperty("rubro",tipo);
        card->setProperty("texto",nombre+" "+tipo+" "+dato(f,"direccion"));
        auto bytes=f.value("foto").toByteArray();
        if(!bytes.isEmpty())new Imagen(l,114,bytes);
        else {
            auto marca=texto(l,nombre.left(2).toUpper(),"sigla");
            marca->setAlignment(Qt::AlignCenter);marca->setFixedHeight(114);
        }
        texto(l,tipo.toUpper(),"menta");
        texto(l,nombre,"h");
        texto(l,dato(f,"direccion"),"gris");
        int codigo=f.value("id").toInt(),n=f.value("disponibles").toInt();
        auto ir=boton(l,n?"Ver productos ("+QString::number(n)+")":"Sin productos disponibles",[this,codigo]{tienda=codigo;mostrar("Productos");},n?"primario":"");
        ir->setEnabled(n>0);
        tarjetas.append(card);
    }
    auto vacio=texto(pagina,"No se encontraron negocios con esos filtros.","gris");
    auto ordenar=[=]{
        int n=0;
        for(auto card:tarjetas){
            grid->removeWidget(card);
            bool visible=card->property("texto").toString().contains(filtro->text().trimmed(),Qt::CaseInsensitive)
                &&(!rubro->currentIndex()||card->property("rubro").toString().compare(rubro->currentText(),Qt::CaseInsensitive)==0);
            card->setVisible(visible);
            if(visible){grid->addWidget(card,n/2,n%2);n++;}
        }
        grid->setColumnStretch(0,1);grid->setColumnStretch(1,1);vacio->setVisible(!n);
    };
    ordenar();
    connect(filtro,&QLineEdit::textChanged,filtro,ordenar);
    connect(rubro,&QComboBox::currentTextChanged,rubro,ordenar);
}
void MainWindow::resizeEvent(QResizeEvent *evento){
    QMainWindow::resizeEvent(evento);
    if(planoInicio)planoInicio->setFixedHeight(qMax(340,height()-330));
}

// El inicio del cliente se dedica al seguimiento. Negocios conserva el catálogo.
void MainWindow::inicioCliente(const Fila &yo){
    if(!s.mensaje().isEmpty())texto(pagina,s.mensaje(),"amarillo");
    auto pedidos=s.pedidos();
    auto panel=caja(pagina);
    panel->setSpacing(10);
    auto cab=fila(panel);
    Filas activos;
    for(const auto &p:pedidos)if(p.value("estado").toInt()<3)activos.push_back(p);
    if(activos.empty()){
        // La retirada solo aparece unos segundos después de la entrega.
        for(const auto &f:pedidos){
            qint64 fin=f.value("fin").toLongLong();
            qint64 queda=fin+Tiempos::retirada-QDateTime::currentMSecsSinceEpoch();
            if(queda<=0 || queda>Tiempos::retirada)continue;
            texto(cab,"Pedido entregado","menta",1);
            texto(cab,dato(f,"chofer")+" se retira","gris");
            Ubicacion tienda(f.value("lat0").toDouble(),f.value("lon0").toDouble());
            auto mapa=new MapaFlota(tienda,gps(f),true);
            mapa->retirar(dato(f,"chofer"),fin);
            mapa->setObjectName("retirada");
            planoInicio=mapa;
            mapa->setFixedHeight(qMax(340,height()-280));
            panel->addWidget(mapa);
            QTimer::singleShot(int(queda)+5,mapa,[this,mapa]{
                if(planoInicio==mapa && s.usuarioId() && actual=="Inicio")mostrar("Inicio");
            });
            return;
        }
        texto(cab,"Tu punto de entrega","h",1);
        texto(cab,"GPS simulado","gris");
        auto mapa=new Mapa(gps(yo),gps(yo),-2);
        mapa->setCursor(Qt::OpenHandCursor);
        planoInicio=mapa;
        mapa->setObjectName("mapaInicio");
        mapa->setFixedHeight(qMax(340,height()-330));
        panel->addWidget(mapa);
        texto(panel,dato(yo,"direccion"),"h");
        texto(panel,"Cuando confirmes una compra, aquí verás el recorrido del mensajero.","gris");
        return;
    }
    Fila pedido=activos.front();
    for(const auto &p:activos)
        if(p.value("id").toInt()==pedidoElegido)pedido=p;
    pedidoElegido=pedido.value("id").toInt();
    int e=pedido.value("estado").toInt();
    texto(cab,"Seguimiento de tu pedido","h",1);
    if(activos.size()>1){
        auto elegir=new QComboBox;
        for(const auto &p:activos)
            elegir->addItem("#"+dato(p,"id")+"  ·  "+dato(p,"negocio"),p.value("id"));
        elegir->setCurrentIndex(elegir->findData(pedidoElegido));
        cab->addWidget(elegir);
        connect(elegir,QOverload<int>::of(&QComboBox::activated),this,[this,elegir](int indice){
            pedidoElegido=elegir->itemData(indice).toInt();mostrar("Inicio");
        });
    }
    texto(cab,estados[e],"menta");
    if(e==1 && !pedido.value("recogido").isNull())texto(cab,"Recogido","amarillo");
    auto local=Ubicacion(pedido.value("lat0").toDouble(),pedido.value("lon0").toDouble());
    auto destino=gps(pedido);
    {
        auto mapa=new MapaFlota(local,destino,true);
        Ubicacion salida(pedido.value("mensajeroLat").toDouble(),pedido.value("mensajeroLon").toDouble());
        mapa->incluir({dato(pedido,"chofer"),salida,local,destino,false,true,e});
        planoInicio=mapa;
    }
    planoInicio->setObjectName("mapaInicio");
    planoInicio->setFixedHeight(qMax(340,height()-330));
    panel->addWidget(planoInicio);
    auto claves=fila(panel);
    if(e<3){
        texto(claves,"●  "+dato(pedido,"chofer")+"  ·  "+dato(pedido,"vehiculo"),"amarillo",1);
        texto(claves,"GPS  ·  "+dato(pedido,"actualizado").right(8),"gris");
    }
    texto(claves,QString("%1 km  ·  Plano simulado").arg(pedido.value("km").toDouble(),0,'f',3),"gris");
    auto barra=new QProgressBar;
    barra->setTextVisible(false);barra->setRange(0,4);barra->setValue(e+1);
    panel->addWidget(barra);
    auto etapas=fila(panel);
    for(int i=0;i<4;i++)texto(etapas,(i<=e?"●  ":"○  ")+estados[i],i<=e?"menta":"gris",1);
    auto pie=fila(panel);
    auto datos=new QVBoxLayout;pie->addLayout(datos,1);
    texto(datos,"#"+dato(pedido,"id")+"   ·   "+dato(pedido,"negocio")+"   ·   "+dinero(pedido.value("total").toLongLong()),"h");
    texto(datos,dato(pedido,"origen")+"   →   "+dato(pedido,"destino"),"gris");
    auto detalle=new QWidget;
    auto lineas=new QVBoxLayout(detalle);
    detallePedido(lineas,pedido);
    panel->addWidget(detalle);
    detalle->hide();
    auto ver=boton(pie,"Ver detalle",[]{});
    connect(ver,&QPushButton::clicked,detalle,[ver,detalle]{
        detalle->setVisible(detalle->isHidden());
        ver->setText(detalle->isHidden()?"Ver detalle":"Ocultar detalle");
    });
}

void MainWindow::catalogo() {
    if(!s.esVendedor()&&tienda)negocio(tienda,false);
    if (s.esVendedor()){
        auto cab=fila(pagina);
        cab->addStretch();
        boton(cab, "+  Nuevo producto", [this] {nuevoProducto();}, "primario");
    }
    auto productos=s.catalogo(tienda);
    if (productos.empty()) {
        auto panel = caja(pagina);
        texto(panel, s.esVendedor() ? "Tu menú está vacío" : "Aún no hay productos disponibles", "h");
        texto(panel, s.esVendedor() ? "Pulsa «Nuevo producto» para añadir una foto, el precio y las existencias." : "Los productos aparecerán aquí cuando un vendedor los publique con stock.", "gris");
        return;
    }
    auto filtro = campo(pagina, "Buscar por producto, negocio o rubro…");
    filtro->setObjectName("busqueda");
    auto grid = new QGridLayout;
    grid->setSpacing(14);
    pagina->addLayout(grid);
    QList<QPair<QWidget *, QString>> fichas;
    for (auto &f : productos) {
        auto tarjeta = new QFrame(grid->parentWidget());
        tarjeta->setObjectName("panel");
        auto l = new QVBoxLayout(tarjeta);
        margen(l, 13);
        int codigo = f.value("id").toInt(), stock = f.value("stock").toInt();
        auto foto = f.value("foto").toByteArray();
        if (!foto.isEmpty())
            new Imagen(l, 139, foto);
        else {
            auto x = texto(l, dato(f, "nombre").left(1).toUpper(), "marca");
            x->setFixedHeight(139);
            x->setAlignment(Qt::AlignCenter);
            x->setStyleSheet("background:#263c52;border-radius:10px;font-size:46px;");
        }
        texto(l, dato(f, "local") + "   /   " + dato(f, "tipo"), "gris");
        texto(l, dato(f, "nombre"), "h");
        texto(l, stock < 0 ? "Disponible" : QString("Stock   %1").arg(stock), "menta");
        auto h = fila(l);
        texto(h, dinero(f.value("precio").toLongLong()), "precio", 1);
        if (!s.esVendedor())
            boton(h, "+ Añadir", [ = ] {s.agregar(codigo, 1); resumenCompra();}, "primario");
        else if (stock >= 0)
            boton(h, "Reponer", [ = ] {bool ok = false; int n = QInputDialog::getInt(this, "Reponer", "Unidades adicionales", 1, 1, 100000, 1, &ok); if (ok) {
            s.reponer(codigo, n)
                ;
                mostrar(actual);
            }
                                  });
        fichas.append(qMakePair(static_cast<QWidget *>(tarjeta), dato(f, "nombre") + " " + dato(f, "local") + " " + dato(f, "tipo")));
    }
    int columnas=s.esVendedor() || width()>=1120?2:1;
    auto ordenar = [ = ](QString q) {
        int n = 0;
        for (auto par : fichas) {
            grid->removeWidget(par.first);
            bool si = par.second.contains(q.trimmed(), Qt::CaseInsensitive);
            par.first->setVisible(si);
            if (si) {
                grid->addWidget(par.first, n / columnas, n % columnas);
                ++n;
            }
        }
        grid->setColumnStretch(0, 1);
        if(columnas>1)grid->setColumnStretch(1, 1);
    };
    ordenar("");
    connect(filtro, &QLineEdit::textChanged, filtro, ordenar);
}
void MainWindow::nuevoProducto() {
    QDialog d(this);
    d.setWindowTitle("Nuevo producto");
    d.resize(440, 480);
    auto l = new QVBoxLayout(&d);
    margen(l, 22);
    texto(l, "Añadir al menú", "titulo");
    auto nombre = campo(l, "Nombre del producto");
    texto(l, "Precio de venta en soles", "gris");
    auto precio = new QDoubleSpinBox;
    precio->setRange(0, 99999.99);
    precio->setPrefix("S/ ");
    precio->setLocale(QLocale::c());
    l->addWidget(precio);
    texto(l, "Unidades disponibles", "gris");
    auto stock = new QSpinBox;
    stock->setRange(0, 1000000);
    l->addWidget(stock);
    auto libre = new QCheckBox("Sin límite de stock");
    l->addWidget(libre);
    connect(libre, &QCheckBox::toggled, stock, &QSpinBox::setDisabled);
    QByteArray foto;
    auto mini = texto(l, "Foto opcional · JPG o PNG", "gris");
    mini->setAlignment(Qt::AlignCenter);
    boton(l, "Elegir imagen", [&] {
        auto ruta = QFileDialog::getOpenFileName(&d, "Foto", {}, "Imágenes (*.jpg *.jpeg *.png)");
        if (ruta.isEmpty())return;
        QImageReader lector(ruta); lector.setAutoTransform(true); auto im = lector.read(); exigir(!im.isNull(), "No se pudo abrir la imagen.");
        im = im.scaled(960, 640, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        QByteArray bytes; QBuffer b(&bytes); exigir(b.open(QIODevice::WriteOnly), "No se pudo preparar la imagen."); exigir(im.save(&b, "PNG"), "No se pudo guardar la imagen."); foto = bytes;
        mini->setPixmap(QPixmap::fromImage(im).scaledToHeight(90, Qt::SmoothTransformation));
    });
    boton(l, "Publicar producto", [&] {s.producto(nombre->text().trimmed(), qRound(precio->value() * 100), libre->isChecked() ? -1 : stock->value(), foto); d.accept();}, "primario");
    if (d.exec() == QDialog::Accepted)
        mostrar("Productos");
}
void MainWindow::repartidores() {
    auto filaAlta=fila(pagina);
    texto(filaAlta,"Ubicación de los mensajeros","h",1);
    boton(filaAlta,"+ Nuevo mensajero",[this]{
        QDialog d(this);
        d.setWindowTitle("Nuevo mensajero");d.resize(515,510);
        auto panel=new QVBoxLayout(&d);margen(panel,20);
        texto(panel,"Registrar en mi negocio","h");
        auto nombre=campo(panel,"Nombre del conductor");
        auto h=fila(panel);
        auto veh=campo(h,"Vehículo"),placa=campo(h,"Placa o identificador");
        auto cred=fila(panel);
        auto email=campo(cred,"Correo del mensajero"),clave=campo(cred,"Clave (mín. 8)");
        clave->setEchoMode(QLineEdit::Password);
        auto punto=selector(panel);
        boton(panel,"Registrar mensajero",[&]{
            bool reactivar=s.puedeReactivarRegistro(placa->text(),email->text());
            if(reactivar && QMessageBox::question(&d,"Reactivar mensajero",
                "La placa corresponde a un mensajero retirado de tu negocio. ¿Reactivarlo con la ubicación y contraseña de este formulario? Se conservarán su nombre, vehículo e historial.",
                QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
            s.mensajero(nombre->text(),veh->text(),placa->text(),punto(),email->text(),clave->text(),reactivar);
            d.accept();
        },"primario");
        if(d.exec()==QDialog::Accepted)mostrar("Mensajeros");
    },"primario");
    auto origen=gps(s.perfil());
    auto flota=s.flota(s.usuarioId());
    auto libres=s.flota(s.usuarioId(),true);
    int proximo=s.cercano(libres,origen).value("id").toInt();
    auto mapa=new MapaFlota(origen,origen,false);
    pagina->addWidget(mapa);
    texto(pagina,"GPS simulado    ·    Verde  Más cercano      Azul  Libre      Amarillo  En reparto","gris");
    if(flota.empty())texto(pagina,"Registra un mensajero para empezar a recibir pedidos.","h");
    for(const auto &f:flota){
        int codigo=f.value("id").toInt();
        QString nombre=dato(f,"nombre");
        bool libre=f.value("libre").toBool();
        Ubicacion tiendaActual(f.value("tiendaLat").toDouble(),f.value("tiendaLon").toDouble());
        Ubicacion entrega(f.value("finLat").toDouble(),f.value("finLon").toDouble());
        mapa->incluir({nombre,gps(f),tiendaActual,entrega,libre,codigo==proximo,0});
        auto l=caja(pagina);
        auto cab=fila(l);
        texto(cab,nombre+"   ·   "+dato(f,"vehiculo")+"   /   "+dato(f,"placa"),"h",1);
        if(f.value("acceso").isNull()){
            if(!f.value("negocio").isNull() || !libre)
                boton(l,"Crear acceso",[this,codigo]{
                    QDialog d(this);d.setWindowTitle("Acceso del mensajero");d.resize(390,200);
                    auto form=new QVBoxLayout(&d);
                    auto correo=campo(form,"Correo del mensajero");
                    auto clave=campo(form,"Contraseña de al menos 8 caracteres");
                    clave->setEchoMode(QLineEdit::Password);
                    boton(form,"Guardar acceso",[&]{s.habilitar(codigo,correo->text(),clave->text());d.accept();},"primario");
                    if(d.exec()==QDialog::Accepted)mostrar("Mensajeros");
                });
            else texto(l,"Registro compartido antiguo sin acceso. Registra un conductor propio.","gris");
        }
        if(libre){
            auto km=origen.distanciaKm(gps(f));
            texto(cab,(codigo==proximo?"Más cercano   ·   ":"Libre   ·   ")+QString::number(km,'f',3)+" km",codigo==proximo?"menta":"gris");
        }else texto(cab,"En reparto   ·   #"+dato(f,"pedido"),"precio");
        {
            auto retirar=boton(cab,"Retirar",[this,codigo,nombre]{
                if(QMessageBox::question(this,"Retirar mensajero","¿Retirar a "+nombre+" de tu flota? Se conservarán sus entregas y podrás reactivarlo.",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes){
                    s.cambiarActivo(codigo,false);mostrar("Mensajeros");
                }
            },"suave");
            retirar->setEnabled(libre);
            if(!libre)texto(l,"Podrás retirarlo cuando termine la entrega.","gris");
        }
    }
    auto bajas=s.retirados();
    if(!bajas.empty()){
        auto ver=boton(pagina,QString("Ver retirados (%1)").arg(int(bajas.size())),[]{});
        auto cajaBajas=caja(pagina);
        auto panel=cajaBajas->parentWidget();panel->hide();
        connect(ver,&QPushButton::clicked,panel,[=]{
            panel->setVisible(!panel->isVisible());
            ver->setText(panel->isVisible()?"Ocultar retirados":QString("Ver retirados (%1)").arg(int(bajas.size())));
        });
        for(const auto &f:bajas){
            auto h=fila(cajaBajas);
            int codigo=f.value("id").toInt();
            texto(h,dato(f,"nombre")+"   ·   "+dato(f,"placa"),"gris",1);
            boton(h,"Reactivar",[this,codigo]{s.cambiarActivo(codigo,true);mostrar("Mensajeros");});
        }
    }
}
void MainWindow::cesta() {
    auto h = fila(pagina);
    if(s.itemsCarrito().empty()){
        texto(h,"Tu carrito está vacío.","h",1);
        boton(h,"Explorar negocios",[this]{mostrar("Negocios");},"primario");
        return;
    }
    auto local=s.fichaProducto(s.itemsCarrito().begin()->first).value("tienda").toInt();
    boton(h,"Añadir más productos",[this,local]{tienda=local;mostrar("Productos");});
    h->addStretch();
    boton(h,"Cancelar compra",[this]{
        if(QMessageBox::question(this,"Cancelar compra","¿Retirar todos los productos del carrito?")==QMessageBox::Yes){
            s.cancelarCompra();tienda=0;mostrar("Negocios");
        }
    },"suave");
    for (auto [p, n] : s.itemsCarrito()) {
        auto f = s.fichaProducto(p);
        auto l = caja(pagina);
        auto linea = fila(l);
        texto(linea, dato(f, "nombre"), "h", 1);
        boton(linea, "−", [ = ] {s.agregar(p, -1); mostrar(actual);});
        texto(linea, QString::number(n), "h");
        boton(linea, "+", [ = ] {s.agregar(p, 1); mostrar(actual);});
        texto(linea, dinero(n * f.value("precio").toLongLong()), "precio");
    }
    Cotizacion c;
    try {
        c = s.cotizar(s.itemsCarrito());
    } catch (const QString &error) {
        texto(pagina, error, "precio");
        return;
    }
    auto l = caja(pagina);
    auto t = s.fichaNegocio(c.tienda);
    texto(l, dato(t, "nombre") + "   /   " + dato(t, "direccion"), "h");
    auto libres=s.flota(c.tienda,true);
    auto mejor=s.cercano(libres,c.origen);
    int propuesto=mejor.value("id").toInt();
    if(propuesto){
        double distancia=c.origen.distanciaKm(gps(mejor));
        texto(l,"Más cercano a la tienda   ·   "+dato(mejor,"nombre")+"   /   "+dato(mejor,"vehiculo")+"   ·   "+QString::number(distancia,'f',3)+" km","menta");
        texto(l,"La línea naranja une la tienda con tu dirección. La tarifa se calcula en línea recta.","gris");
    }else texto(l,"No hay mensajeros libres para este negocio. Tu carrito queda guardado.","precio");
    texto(l, "Productos   " + dinero(c.subtotal) + "        Envío   " + dinero(c.envio));
    auto total = fila(l);
    texto(total, "Total   " + dinero(c.subtotal + c.envio), "precio", 1);
    auto confirmar=boton(total,propuesto?"Pedir con "+dato(mejor,"nombre").section(' ',0,0):"Sin mensajeros",[this,c,propuesto]{
        pedidoElegido=s.confirmar(c,propuesto);mostrar("Inicio");
    },"primario");
    confirmar->setEnabled(propuesto>0);
    auto mapa=new MapaFlota(c.origen,c.destino,true);
    l->addWidget(mapa);
    for(const auto &f:libres)
        mapa->incluir({dato(f,"nombre"),gps(f),c.origen,c.destino,true,f.value("id").toInt()==propuesto,0});
    texto(l, QString("Plano simulado   ·   %1 km en línea recta   ·   S/ 3.00 + S/ 1.50 por km").arg(c.km, 0, 'f', 3), "gris");

}
void MainWindow::seguimiento(Fila f) {
    auto l = caja(pagina);
    int e = f.value("estado").toInt(), codigo = f.value("id").toInt();
    auto h = fila(l);
    texto(h, "Pedido #" + QString::number(codigo) + "   /   " + dato(f, "negocio"), "h", 1);
    texto(h, estados[e], "menta");
    texto(l, dato(f, "fecha") + "     ·     " + dato(f, "comprador") + "     ·     " + dinero(f.value("total").toLongLong()), "gris");
    {
        Ubicacion local(f.value("lat0").toDouble(),f.value("lon0").toDouble());
        if(e<3){
            auto mapa=new MapaFlota(local,gps(f),true);
            Ubicacion salida(f.value("mensajeroLat").toDouble(),f.value("mensajeroLon").toDouble());
            mapa->incluir({dato(f,"chofer"),salida,local,gps(f),false,true,e});
            l->addWidget(mapa);
            texto(l,"Posición comunicada a las "+dato(f,"actualizado").right(8)+"   ·   Amarillo  Mensajero     Rojo  Entrega","gris");
        }else {
            auto mapa=new Mapa(local,gps(f),3);
            mapa->setObjectName("rutaHistorial");
            l->addWidget(mapa);
        }
        texto(l, QString("GPS simulado   ·   %1 km en línea recta   ·   ").arg(f.value("km").toDouble(), 0, 'f', 3) + dato(f, "origen") + "  →  " + dato(f, "destino"), "gris");
    }
    if(!f.value("recogido").isNull())texto(l,"Recogida confirmada   ·   "+dato(f,"recogido"),"menta");
    texto(l, (e==3?"Entregó   ":"Reparte   ") + dato(f, "chofer") + "   /   " + dato(f, "vehiculo") + "   ·   " + dato(f, "placa"));
    detallePedido(l,f);
    if(e==3){
        QStringList eventos;
        for (auto &ev : s.eventosPedido(codigo))
            eventos << estados[ev.value("estado").toInt()] + "   " + dato(ev, "fecha");
        texto(l, eventos.join("\n"), "gris");
    }
}
void MainWindow::detallePedido(QVBoxLayout *l,const Fila &f){
    int codigo=f.value("id").toInt();
    if(s.esVendedor()||s.esMensajero())texto(l,"Tel. "+dato(f,"contacto"),"gris");
    for (auto &d : s.detallePedido(codigo))
        texto(l, dato(d, "cantidad") + " × " + dato(d, "nombre") + "      " + dinero(d.value("precio").toLongLong()*d.value("cantidad").toInt()));
    texto(l, "Envío incluido   " + dinero(f.value("envio").toLongLong()), "gris");
}
void MainWindow::pedidos(bool historial) {
    int n=0;
    for(const auto &f:s.pedidos()){
        if((f.value("estado").toInt()==3)!=historial)continue;
        seguimiento(f);
        ++n;
    }
    if(!n)texto(pagina,historial?"Aún no hay entregas completadas.":"No tienes pedidos en curso.","gris");
}
void MainWindow::cuenta() {
    auto f = s.perfil();
    auto l = caja(pagina);
    texto(l, dato(f, "nombre"), "titulo");
    texto(l, dato(f, "rol") + "   ·   " + dato(f, "correo") + "   ·   " + dato(f, "telefono"));
    texto(l, dato(f, "direccion") + "   /   GPS   " + dato(f, "lat") + ", " + dato(f, "lon"), "gris");
    texto(l, "SQLite   ·   " + QDir::toNativeSeparators(s.rutaBase()), "menta");

    if(!s.esVendedor())archivos();
    if (s.esVendedor()) {
        texto(pagina, "Clientes de mi tienda", "h");
        auto clientes = s.clientesNegocio();
        if (clientes.empty())
            texto(pagina, "Aquí aparecerán los clientes que hagan pedidos.", "gris");
        for (auto &c : clientes)
            texto(pagina, dato(c, "nombre") + "   /   " + dato(c, "telefono"));
    }
}

// El panel tiene su propio desplazamiento. No se reconstruye el catálogo.
void MainWindow::resumenCompra(){
    auto w=new QFrame;
    w->setObjectName("lateral");
    auto l=new QVBoxLayout(w);margen(l,16);
    if(auto anterior=lateral->takeWidget()){anterior->hide();anterior->deleteLater();}
    lateral->setWidget(w);
    texto(l,"Tu pedido","titulo");
    int unidades=0;
    for(auto item:s.itemsCarrito())unidades+=item.second;
    if(menuCarrito)menuCarrito->setText(unidades?QString("Carrito  (%1)").arg(unidades):"Carrito");
    if(!unidades){
        texto(l,"Añade un producto para ver las cantidades y el total.","gris");
        l->addStretch();return;
    }
    try{
        auto c=s.cotizar(s.itemsCarrito());
        texto(l,dato(s.fichaNegocio(c.tienda),"nombre")+"   ·   "+QString::number(unidades)+" ud.","menta");
        for(const auto &f:c.productos){
            int codigo=f.value("id").toInt(),n=c.cantidades.at(codigo);
            auto precio=f.value("precio").toLongLong();
            auto bloque=caja(l);margen(bloque,11);
            texto(bloque,dato(f,"nombre"),"h");
            texto(bloque,dinero(precio)+" por unidad","gris");
            auto h=fila(bloque);
            boton(h,"−",[this,codigo]{s.agregar(codigo,-1);resumenCompra();});
            texto(h,QString::number(n));
            boton(h,"+",[this,codigo]{s.agregar(codigo,1);resumenCompra();});
            texto(h,dinero(n*precio),"menta",1)->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
        }
        auto importe=[&](QString nombre,qint64 valor,QString estilo){
            auto h=fila(l);texto(h,nombre,estilo,1);texto(h,dinero(valor),estilo);
        };
        importe("Subtotal",c.subtotal,"gris");
        importe("Envío",c.envio,"gris");
        importe("Total",c.subtotal+c.envio,"precio");
    }catch(const QString &error){texto(l,error,"precio");}
    boton(l,"Revisar pedido",[this]{mostrar("Carrito");},"primario");
    l->addStretch();
}
void MainWindow::bandeja(const Fila &yo){
    const auto local=s.miNegocioReparto();
    const bool asignado=!local.isEmpty();
    auto mostrarTienda=[&](QBoxLayout *l){
        if(asignado){
            auto nombre=texto(l,"Mi tienda: "+dato(local,"nombre"),"menta");
            nombre->setObjectName("miTiendaReparto");
            texto(l,dato(local,"tipo")+"   ·   "+dato(local,"direccion")+"   ·   "+
                QString::number(gps(yo).distanciaKm(gps(local)),'f',2)+" km en línea recta desde tu GPS guardado","gris");
        }else texto(l,"Sin tienda asignada (flota compartida).","gris");
    };
    if(actual=="Mi ubicación"){
        auto panel=caja(pagina);
        texto(panel,"Marca tu posición o escribe las coordenadas","h");
        mostrarTienda(panel);
        texto(panel,"Último reporte   ·   "+dato(yo,"actualizado"),"gris");
        auto punto=selector(panel,gps(yo));
        auto mapa=static_cast<Mapa*>(panel->parentWidget()->findChild<QWidget*>("selectorGPS"));
        mapa->setEtiquetaActual("Tú");
        mapa->setFixedHeight(qMax(230,height()-490));
        bool conPedido=false;
        for(const auto &pedido:s.pedidos())if(pedido.value("estado").toInt()<3){
            mapa->referencias({pedido.value("lat0").toDouble(),pedido.value("lon0").toDouble()},gps(pedido));
            texto(panel,"Amarillo   Tu posición      Verde   Tienda del pedido      Rojo   Entrega","gris");
            conPedido=true;
            break;
        }
        if(!conPedido && asignado){
            mapa->referenciaTienda(gps(local));
            texto(panel,"Amarillo   Tu posición      Verde   Tu tienda","gris");
        }
        boton(panel,"Actualizar ubicación",[this,punto]{
            s.ubicar(punto());mostrar("Mi ubicación");statusBar()->show();statusBar()->showMessage("Ubicación guardada",3500);
        },"primario");
        return;
    }
    if(actual=="Mi cuenta"){
        auto l=caja(pagina);
        texto(l,dato(yo,"nombre"),"titulo");
        texto(l,dato(yo,"correo"),"gris");
        texto(l,dato(yo,"vehiculo")+"   /   "+dato(yo,"placa"),"h");
        texto(l,yo.value("libre").toBool()?"Disponible":"En reparto","menta");
        mostrarTienda(l);
        return;
    }
    int cantidad=0;
    for(const auto &f:s.pedidos()){
        int e=f.value("estado").toInt();
        if(e==3)continue;
        ++cantidad;
        int codigo=f.value("id").toInt();
        bool recogido=!f.value("recogido").isNull();
        auto h=fila(pagina);
        texto(h,"Entrega asignada","h",1);
        QString accion=e==0?"Marcar preparando":e==1?(recogido?"Iniciar viaje":"Recogí el pedido"):"Confirmar entrega";
        boton(h,accion,[this,codigo,e,recogido]{
            if(e==2 && QMessageBox::question(this,"Confirmar entrega","¿El cliente recibió el pedido?",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            s.avanzar(codigo,e,recogido);
            mostrar("Inicio");
        },"primario");
        seguimiento(f);
    }
    if(!cantidad){
        auto l=caja(pagina);
        texto(l,"Disponible para entregas","menta");
        texto(l,"Aquí aparecerá tu próximo pedido. Mantén al día tu posición en Mi ubicación. También se muestra tu tienda asignada.","gris");
        mostrarTienda(l);
        auto mapa=new Mapa(gps(yo),gps(yo),-1);
        mapa->setEtiquetaActual("Tú");
        if(asignado){
            mapa->referenciaTienda(gps(local));
            texto(l,"Amarillo   Tu posición      Verde   Tu tienda","gris");
        }
        mapa->setFixedHeight(320);l->addWidget(mapa);
        texto(l,"Último reporte   ·   "+dato(yo,"actualizado"),"gris");
    }
}

void MainWindow::archivos(){
    auto panel=caja(pagina);
    texto(panel,"Carrito binario","h");
    texto(panel,"Cada cambio guarda un borrador. Serializa una copia para recuperarla después de confirmar o cancelar la compra.","gris");
    auto ruta=texto(panel,QDir::toNativeSeparators(s.rutaCarrito()),"menta");
    ruta->setTextInteractionFlags(Qt::TextSelectableByMouse);
    if(!s.mensaje().isEmpty())texto(panel,s.mensaje(),"amarillo");
    if(!s.itemsCarrito().empty()){
        try{
            auto bytes=s.serializar();
            texto(panel,QString("DPBN   /   versión 1      ·      %1 bytes      ·      %2 productos").arg(bytes.size()).arg(int(s.itemsCarrito().size())),"h");
            for(const auto &item:s.itemsCarrito()){
                auto f=s.fichaProducto(item.first);
                texto(panel,QString("%1   ×   %2").arg(item.second).arg(dato(f,"nombre")));
            }
            auto hex=texto(panel,QString::fromLatin1(bytes.left(30).toHex(' ')),"gris");
            hex->setTextInteractionFlags(Qt::TextSelectableByMouse);
            hex->setToolTip("Cabecera del archivo en hexadecimal");
        }catch(const QString &error){texto(panel,error,"amarillo");}
    }else texto(panel,"El carrito está vacío. Puedes recuperar una copia o añadir productos.","gris");
    auto h=fila(panel);
    auto guardar=boton(h,"Serializar (.bin)",[this]{
        auto ruta=QFileDialog::getSaveFileName(this,"Serializar carrito",QFileInfo(s.rutaBase()).absolutePath()+"/MiCarrito.bin","Carrito (*.bin)");
        if(ruta.isEmpty())return;
        if(!ruta.endsWith(".bin",Qt::CaseInsensitive)){
            ruta+=".bin";
            if(QFileInfo::exists(ruta) && QMessageBox::question(this,"Reemplazar copia","¿Reemplazar "+ruta+"?",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        }
        s.serializarArchivo(ruta);
        QMessageBox::information(this,"Copia guardada",QDir::toNativeSeparators(ruta));
    },"primario");
    guardar->setEnabled(!s.itemsCarrito().empty());
    boton(h,"Deserializar (.bin)",[this]{
        auto ruta=QFileDialog::getOpenFileName(this,"Recuperar carrito",QFileInfo(s.rutaBase()).absolutePath(),"Carrito (*.bin)");
        if(ruta.isEmpty())return;
        if(!s.itemsCarrito().empty() && QMessageBox::question(this,"Recuperar compra","¿Sustituir el carrito actual con la copia?",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        s.deserializarArchivo(ruta);
        mostrar("Carrito");
    });
    texto(panel,"La copia guarda productos y cantidades de esta cuenta. Al cargarla se verifican las existencias y se aplican los precios actuales.","gris");
}
