#include <QProgressBar>
#include <QLineEdit>
#include "mainwindow.h"
#include "Mapa.h"
#include "CuadriculaMapa.h"
#include "Entidades.h"
#include "Tiempos.h"
#include <iostream>
#include <cmath>
// Solo usa una carpeta temporal. Nunca abre la base del usuario.
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    QTemporaryDir tmp;
    if (!tmp.isValid())
        return 2;
    try {
        Sistema s(tmp.filePath("Prueba.db"));
        // Verifica que las consultas privadas no se expongan sin sesión.
        bool bloqueoSinSesion=false;
        try { s.perfil(); } catch (const QString &) { bloqueoSinSesion=true; }
        exigir(bloqueoSinSesion, "Perfil accesible sin sesión");
        std::cout << "OK  Perfil protegido sin sesión" << std::endl;
        MainWindow w(s);
        if(app.arguments().contains("--capturas"))w.resize(1130,970);
        w.show();
        auto captura = [&](QString nombre) {
            app.processEvents();
            if (app.arguments().contains("--capturas"))
                w.grab().save(nombre + ".png");
        };
        auto comprobar = [](bool ok, QString t) {
            exigir(ok, t);
            std::cout << "OK  " << t.toStdString() << std::endl;
        };
        // Pruebas del modelo de dominio, sin depender de una tabla SQL.
        Cliente clienteModelo(1,"Alex",{-15.837,-70.016},"Av. El Sol");
        Negocio negocioModelo(2,"La esquina",{-15.84,-70.025},"Restaurante");
        comprobar(negocioModelo.datosValidos() && negocioModelo.tarifaEntrega(clienteModelo)==453,
                  "Modelo Cliente y Negocio: GPS y tarifa");
        Mensajero cercaModelo(3,"Eva",{-15.842,-70.028},"Moto","TEST-2",true);
        Mensajero lejosModelo(4,"Leo",{-15.8375,-70.016},"Auto","TEST-1",true);
        comprobar(cercaModelo.estaLibre() && cercaModelo.datosValidos() &&
                  cercaModelo.distanciaA(negocioModelo.getUbicacion())<lejosModelo.distanciaA(negocioModelo.getUbicacion()),
                  "Modelo Mensajero: distancia y disponibilidad");
        Producto productoModelo(1,2,"Menú",1250,3), ilimitado(2,2,"Agua",300,-1);
        comprobar(productoModelo.datosValidos() && productoModelo.cantidadDisponible(3) &&
                  !productoModelo.cantidadDisponible(4) && !productoModelo.cantidadDisponible(0) &&
                  productoModelo.importe(3)==3750 && ilimitado.cantidadDisponible(999) &&
                  !ilimitado.cantidadDisponible(1000),"Modelo Producto: stock e importe");
        Pedido pedidoModelo(1,1,2,3,1.02,453,4203);
        comprobar(pedidoModelo.avanzar(false) && pedidoModelo.getEstado()==Pedido::Preparando &&
                  !pedidoModelo.avanzar(false) && pedidoModelo.avanzar(true) &&
                  pedidoModelo.getEstado()==Pedido::EnCamino && pedidoModelo.avanzar(true) &&
                  pedidoModelo.getEstado()==Pedido::Entregado && !pedidoModelo.avanzar(true),
                  "Modelo Pedido: estados y recogida obligatoria");
        for(double z : {.0001,.0002,.01,.5,1.,6.,32.}) {
            const double x=-1000000./z,y=1000000./z;
            auto g=CuadriculaMapa::calcular(x,y,x+1600./z,y+600./z,z);
            comprobar(g.columnas>0 && g.filas>0 && g.columnas<=26 && g.filas<=20 &&
                      g.x<=x && g.y<=y && g.x+g.columnas*g.pasoX>=x+1600./z &&
                      g.y+g.filas*g.pasoY>=y+600./z,"Cuadrícula acotada con zoom "+QString::number(z));
        }
        {
            Mapa extremo({-89,-179},{-89,-179},-1);
            extremo.resize(800,166);
            extremo.referencias({89,179},{0,0});
            for(auto *b : extremo.findChildren<QPushButton*>())
                if(b->text()=="−") for(int i=0;i<25;++i)b->click();
            comprobar(!extremo.grab().isNull(),"Renderizado del mapa con GPS extremos y zoom mínimo");
            for(auto *b : extremo.findChildren<QPushButton*>())
                if(b->text()=="+") for(int i=0;i<45;++i)b->click();
            comprobar(!extremo.grab().isNull(),"Renderizado del mapa con zoom máximo");
        }
        auto rechazar = [&](std::function<void()> op, QString t) {
            bool fallo = false;
            try {
                op();
            } catch (QString) {
                fallo = true;
            }
            comprobar(fallo, t);
        };
        captura("Acceso");
        auto pulsar = [&](QString t) {
            for (auto b : w.centralWidget()->findChildren<QPushButton *>())
                if (b->text() == t) {
                    b->click();
                    app.processEvents();
                    return;
                }
            throw QString("Botón no encontrado: ") + t;
        };
        pulsar("Crear cuenta");
        auto gps=w.centralWidget()->findChildren<QLineEdit *>("gps");
        comprobar(gps.size()==2&&gps[0]->text()=="-15.840000"&&gps[1]->text()=="-70.025000","GPS del cliente visible");
        auto clickGPS=[&]{
            auto raiz=QApplication::activeModalWidget()?QApplication::activeModalWidget():w.centralWidget();
            auto mapa=raiz->findChild<QWidget *>("selectorGPS");
            QPointF p(mapa->width()*.32,mapa->height()*.36);
            QMouseEvent pulsarMapa(QEvent::MouseButtonPress,p,p,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
            QMouseEvent soltar(QEvent::MouseButtonRelease,p,p,Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
            app.sendEvent(mapa,&pulsarMapa);app.sendEvent(mapa,&soltar);
        };
        clickGPS();
        comprobar(gps[0]->text()!="-15.840000"&&gps[1]->text()!="-70.025000","Clic en el plano");
        QString antes=gps[0]->text();pulsar("+");clickGPS();
        comprobar(antes!=gps[0]->text(),"Zoom modifica la escala GPS");
        pulsar("Centrar");
        captura("Cliente");
        w.centralWidget()->findChild<QComboBox *>()->setCurrentIndex(1);
        captura("Registro");
        pulsar("Volver");
        comprobar(s.basePruebas().leer("SELECT * FROM cuentas").empty() && s.basePruebas().leer("SELECT * FROM pedidos").empty(), "Inicio vacío");
        Registro v = {"Vendedor", "Lucía", "v@example.test", "temporal1", "999000000", "Plaza de Armas", "La esquina", "Hamburguesas", {-15.84, -70.025}};
        Registro c = {"Cliente", "Alex", "c@example.test", "temporal2", "988000000", "Av. El Sol", "", "", {-15.837, -70.016}};
        s.registrar(v);
        s.registrar(c);
        rechazar([&] {s.registrar(v);}, "Correo duplicado");
        rechazar([&] {s.ingresar(v.correo, "incorrecta");}, "Contraseña incorrecta");
        s.ingresar(v.correo, v.clave);
        QByteArray foto;
        QFile archivo("foto_prueba.png");
        if(archivo.open(QIODevice::ReadOnly))foto=archivo.readAll();
        if(foto.isEmpty()){
            QImage muestra(150,100,QImage::Format_RGB32);muestra.fill(QColor("#225555"));
            QBuffer b(&foto);exigir(b.open(QIODevice::WriteOnly),"Error de imagen");muestra.save(&b,"PNG");
        }
        s.fotoNegocio(foto);
        comprobar(s.basePruebas().uno("SELECT foto FROM imagenes_negocio").value(0).toByteArray()==foto,"Imagen de negocio persistente");
        s.fotoNegocio({});
        comprobar(s.basePruebas().leer("SELECT * FROM imagenes_negocio").empty(),"Quitar imagen");
        s.fotoNegocio(foto);
        s.producto("Hamburguesa clásica", 1500, 4, foto);
        s.producto("Papas rústicas", 550, -1, {});
        w.mostrar("Productos");
        captura("Menu");
        Registro farmacia={"Vendedor","Ana","ana@example.test","temporal3","988000001","Calle Norte","Botica del Lago","Farmacia",{-15.843,-70.02}};
        s.registrar(farmacia);
        s.ingresar(farmacia.correo,farmacia.clave);
        s.producto("Algodón",400,10,{});
        w.mostrar();captura("Farmacia");
        s.ingresar(c.correo, c.clave);
        w.mostrar();
        captura("Inicio");
        comprobar(w.centralWidget()->findChild<QWidget*>("mapaInicio") && !w.centralWidget()->findChild<QLineEdit*>("busqueda"),"Inicio muestra ubicación sin repetir el directorio");
        pulsar("Negocios");
        captura("Negocios");
        pulsar("Ver productos (2)");
        int botones=0;
        for(auto b:w.centralWidget()->findChildren<QPushButton*>())if(b->text()=="+ Añadir")botones++;
        comprobar(botones==2,"Solo los productos de la tienda elegida");
        pulsar("+ Añadir");
        pulsar("+");comprobar(s.itemsCarrito().at(2)==2,"El lateral incrementa unidades");
        pulsar("−");comprobar(s.itemsCarrito().at(2)==1 && w.centralWidget()->findChild<QLineEdit*>("busqueda"),"Se conserva el catálogo");
        pulsar("Revisar pedido");pulsar("Añadir más productos");
        rechazar([&]{s.agregar(3,1);},"Evita mezclar negocios");
        s.agregar(1, 2);w.mostrar("Productos");captura("Lateral");
        rechazar([&] {s.agregar(1, 3);}, "Exceso de stock");
        auto bytes = s.serializar();
        auto destino=tmp.filePath("copia.bin");
        comprobar(bytes.startsWith("DPBN") && CarritoBin::leer(s.rutaCarrito())==bytes,"Borrador automático en binario real");
        w.mostrar("Mi cuenta");captura("Binario");
        s.serializarArchivo(destino);
        comprobar(CarritoBin::leer(destino)==bytes,"Copia .bin manual");
        rechazar([&]{s.serializarArchivo(tmp.filePath("carrito.txt"));},"Se exige la extensión bin");
        auto roto=bytes;roto[20]=char(roto[20]^1);
        CarritoBin::escribir(tmp.filePath("roto.bin"),roto);
        rechazar([&]{s.deserializarArchivo(tmp.filePath("roto.bin"));},"Se rechaza un archivo alterado");
        comprobar(s.serializar()==bytes,"El fallo conserva el carrito");
        rechazar([&]{s.restaurar(bytes.left(24));},"No se admite un archivo truncado");
        QFile::remove(s.rutaCarrito());
        s.ingresar(c.correo,c.clave);
        comprobar(CarritoBin::leer(s.rutaCarrito())==bytes,"Reconstrucción del archivo desde SQLite");
        QByteArray legado=R"({"cliente":2,"version":1,"items":[{"producto":1,"cantidad":2},{"producto":2,"cantidad":1}]})";
        s.basePruebas().ejecutar("UPDATE carritos SET contenido=? WHERE cliente=?",{legado,s.usuarioId()});
        s.ingresar(c.correo,c.clave);
        comprobar(s.serializar()==bytes && s.basePruebas().uno("SELECT contenido FROM carritos").value(0).toByteArray()==bytes,"Migración del borrador anterior");
        s.salir();s.ingresar(c.correo,c.clave);
        comprobar(s.itemsCarrito().size()==2,"Guardado automático del carrito");
        s.cancelarCompra();s.salir();s.ingresar(c.correo,c.clave);
        comprobar(s.itemsCarrito().empty(),"Cancelar elimina el borrador");
        comprobar(!QFile::exists(s.rutaCarrito()) && QFile::exists(destino),"Cancelar conserva la copia exportada");
        s.deserializarArchivo(destino);
        comprobar(s.itemsCarrito().at(1) == 2 && s.itemsCarrito().at(2) == 1, "Deserialización de productos y cantidades");
        rechazar([&] {s.restaurar("{}");}, "Archivo inválido");
        auto cot = s.cotizar(s.itemsCarrito());
        comprobar(cot.subtotal == 3550 && cot.km > 1 && cot.km < 1.03 && cot.envio == 453, "Haversine, envío y subtotal");
        rechazar([&] {s.confirmar(cot);}, "Sin mensajeros");
        comprobar(s.pedidos().empty() && s.itemsCarrito().size() == 2, "Carrito intacto");
        s.ingresar(v.correo, v.clave);
        s.mensajero("Leo","Auto","TEST-1",{-15.8375,-70.016},"leo@demo.pe","temporal4");
        s.mensajero("Eva","Moto","TEST-2",{-15.842,-70.028},"eva@demo.pe","temporal5");
        rechazar([&]{s.mensajero("X","Moto","XX",{-15.84,-70.02},"eva@demo.pe","temporal6");},"Correo de reparto duplicado revierte el alta");
        auto rechazarMensaje=[&](std::function<void()> op,QString esperado){
            QString error;
            try{op();}catch(const QString &e){error=e;}
            comprobar(error.contains(esperado,Qt::CaseInsensitive),"Aviso específico: "+esperado);
        };
        rechazarMensaje([&]{s.mensajero("Duplicado","Moto"," test-2 ",{-15.84,-70.02},"nuevo@demo.pe","temporal6");},"placa");
        rechazarMensaje([&]{s.mensajero("Duplicado","Moto","NUEVA",{-15.84,-70.02}," EVA@demo.pe ","temporal6");},"correo");
        comprobar(s.basePruebas().leer("SELECT id FROM mensajeros").size()==2,"Duplicados no crean registros parciales");
        s.cambiarActivo(2,false);
        comprobar(s.puedeReactivarRegistro(" test-2 "," EVA@demo.pe "),"Reconoce retiro del propio negocio");
        comprobar(!s.puedeReactivarRegistro("TEST-2","otro@demo.pe"),"No permite cambiar el correo de un retirado desde el alta");
        rechazarMensaje([&]{s.mensajero("Eva","Moto","TEST-2",{-15.842,-70.028},"eva@demo.pe","temporal5");},"reactivación");
        s.ingresar(farmacia.correo,farmacia.clave);
        comprobar(!s.puedeReactivarRegistro("TEST-2","eva@demo.pe"),"Otro negocio no puede recuperar la identidad");
        rechazarMensaje([&]{s.mensajero("Eva","Moto","TEST-2",{-15.842,-70.028},"eva@demo.pe","temporal5",true);},"placa");
        s.ingresar(v.correo,v.clave);
        s.mensajero("Eva","Moto","TEST-2",{-15.842,-70.028},"eva@demo.pe","temporal5",true);
        comprobar(s.flota(s.usuarioId(),true).size()==2 && s.basePruebas().leer("SELECT id FROM mensajeros").size()==2,"Reactivación conserva el identificador");
        s.basePruebas().ejecutar("DELETE FROM acceso_reparto WHERE mensajero=1");
        comprobar(s.flota(s.usuarioId(),true).size()==1,"Mensajeros antiguos requieren acceso");
        s.habilitar(1,"leo@demo.pe","temporal4");
        w.mostrar("Mensajeros");
        captura("Flota");
        bool gpsMensajero=false;
        QTimer::singleShot(60,[&]{
            auto d=QApplication::activeModalWidget();
            if(!d)return;
            clickGPS();
            gpsMensajero=d->findChildren<QLineEdit*>("gps")[0]->text()!="-15.840000";
            d->close();
        });
        pulsar("+ Nuevo mensajero");
        comprobar(gpsMensajero,"GPS del mensajero");
        int tienda=s.usuarioId();
        s.ingresar(farmacia.correo,farmacia.clave);
        comprobar(s.flota(s.usuarioId()).empty(),"Cada tienda gestiona su propia flota");
        rechazar([&]{s.cambiarActivo(2,false);},"Otro vendedor no puede retirar al conductor");
        s.ingresar(v.correo,v.clave);
        s.basePruebas().ejecutar("UPDATE mensajeros SET libre=0 WHERE id=2");
        rechazar([&]{s.cambiarActivo(2,false);},"Baja bloqueada si está ocupado");
        s.basePruebas().ejecutar("UPDATE mensajeros SET libre=1 WHERE id=2");
        s.cambiarActivo(2,false);
        comprobar(s.flota(tienda,true).size()==1,"Los retirados desaparecen del mapa y del reparto");
        s.cambiarActivo(2,true);
        comprobar(s.flota(tienda,true).size()==2,"Reactivar un mensajero");
        s.ingresar(c.correo, c.clave);
        s.restaurar(bytes);
        w.mostrar("Carrito");
        captura("Carrito");
        auto candidato=s.cercano(s.flota(tienda,true),cot.origen);
        comprobar(candidato.value("nombre")=="Eva","El más cercano al negocio gana aunque otro esté más cerca del cliente");
        rechazar([&]{s.cambiarActivo(2,false);},"El cliente no administra mensajeros");
        rechazar([&]{s.confirmar(cot,1);},"Se rechaza un candidato distinto al más cercano");
        
        auto cotDesactualizada = cot;
        cotDesactualizada.cantidades[1] = 1;
        rechazar([&]{s.confirmar(cotDesactualizada);}, "Se rechaza una cotización con cantidades distintas");
        s.basePruebas().ejecutar("CREATE TEMP TRIGGER fallo BEFORE INSERT ON historial BEGIN SELECT RAISE(ABORT,'prueba'); END");
        rechazar([&] {s.confirmar(cot);}, "Error provocado al final de la transacción");
        s.basePruebas().ejecutar("DROP TRIGGER fallo");
        comprobar(s.pedidos().empty() && s.basePruebas().leer("SELECT * FROM mensajeros WHERE libre=1").size() == 2 && s.basePruebas().uno("SELECT stock FROM productos WHERE id=1").value(0).toInt() == 4, "Reversión de reserva y stock");
        pulsar("Pedir con Eva");
        int id = s.pedidos().front().value("id").toInt();
        comprobar(s.detallePedido(id).size()==2 && s.eventosPedido(id).size()==1,"Lectura de detalle e historial mediante controlador");
        s.ingresar(farmacia.correo,farmacia.clave);
        rechazar([&]{s.detallePedido(id);},"Detalle privado de otro negocio");
        rechazar([&]{s.eventosPedido(id);},"Historial privado de otro negocio");
        s.ingresar(c.correo,c.clave);
        comprobar(s.pedidos().front().value("chofer") == "Eva" && s.pedidos().front().value("total").toInt() == 4003, "Más cercano y total");
        comprobar(s.basePruebas().uno("SELECT stock FROM productos WHERE id=1").value(0).toInt() == 2 && s.basePruebas().uno("SELECT libre FROM mensajeros WHERE id=2").value(0).toInt() == 0, "Descuento y reserva");
        comprobar(s.basePruebas().leer("SELECT * FROM carritos").empty(),"El pedido confirmado elimina el borrador");
        auto mapa=w.centralWidget()->findChild<QWidget*>("mapaInicio");
        comprobar(mapa && mapa->height()>282,"Confirmar abre Inicio con mapa ampliado"); captura("Pendiente");
        auto esperar=[&](int ms){
            QEventLoop espera;
            QTimer::singleShot(ms,&espera,&QEventLoop::quit);
            espera.exec();
        };
        rechazar([&]{s.avanzar(id,0,false);},"Un cliente no puede avanzar una entrega");
        rechazar([&]{s.miNegocioReparto();},"Un cliente no puede consultar una tienda de reparto");
        s.basePruebas().ejecutar("UPDATE recorridos SET inicio=1");
        esperar(700);
        comprobar(s.pedidos().front().value("estado").toInt()==0,"El tiempo no modifica la orden");
        rechazar([&]{s.entrarMensajero("eva@demo.pe","incorrecta");},"Clave de reparto incorrecta");
        s.entrarMensajero("leo@demo.pe","temporal4");
        comprobar(s.pedidos().empty(),"Bandeja aislada por mensajero");
        auto localLeo=s.miNegocioReparto();
        comprobar(localLeo.value("id").toInt()==tienda && localLeo.value("nombre").toString()=="La esquina" &&
            gps(localLeo).getLatitud()==v.punto.getLatitud() && gps(localLeo).getLongitud()==v.punto.getLongitud(),
            "Mensajero sin pedidos consulta exclusivamente la tienda asignada");
        w.mostrar("Mi ubicación");
        auto nombreLocal=w.centralWidget()->findChild<QLabel*>("miTiendaReparto");
        comprobar(nombreLocal && nombreLocal->text()=="Mi tienda: La esquina","Mi ubicación muestra tienda sin pedidos");
        comprobar(w.centralWidget()->findChild<QWidget*>("selectorGPS"),"Selector de GPS permanece disponible");
        captura("TiendaSinPedidos");

        rechazar([&]{s.avanzar(id,0,false);},"Un conductor no modifica entregas ajenas");
        rechazar([&]{s.detallePedido(id);},"Un conductor no consulta detalles ajenos");
        pulsar("Cerrar sesión");pulsar("Soy mensajero");captura("AccesoMensajero");
        auto campos=w.centralWidget()->findChildren<QLineEdit*>();
        campos.at(0)->setText("eva@demo.pe");campos.at(1)->setText("temporal5");
        pulsar("Iniciar sesión");
        comprobar(s.esMensajero() && s.pedidos().size()==1,"Login exclusivo y pedido asignado");
        rechazar([&]{s.agregar(1,1);},"El mensajero no tiene carrito");
        rechazar([&]{s.avanzar(id,2,false);},"No se permite saltar al final");
        pulsar("Marcar preparando");
        rechazar([&]{s.avanzar(id,0,false);},"Protección contra doble avance");
        pulsar("Recogí el pedido");
        comprobar(!s.pedidos().front().value("recogido").isNull(),"Recogida guardada");
        pulsar("Iniciar viaje");
        pulsar("Mi ubicación");
        rechazar([&]{s.ubicar({-100,0});},"GPS inválido bloqueado");
        clickGPS();captura("Ubicacion");
        pulsar("Actualizar ubicación");
        comprobar(s.perfil().value("lat").toDouble()!=-15.84,"Clic del mensajero actualiza GPS");
        s.ubicar({-15.838,-70.020});w.mostrar();captura("Mensajero");
        s.ingresar(c.correo,c.clave);w.mostrar();
        comprobar(s.pedidos().front().value("mensajeroLat").toDouble()==-15.838,"Cliente recibe el GPS publicado");
        captura("Seguimiento");
        {
            auto segunda=QSqlDatabase::addDatabase("QSQLITE","otraVentana");
            segunda.setDatabaseName(s.rutaBase());exigir(segunda.open(),"Segunda conexión");
            auto antes=s.firmaCambios(false);
            QSqlQuery q(segunda);
            comprobar(q.exec("UPDATE mensajeros SET lat=-15.8382 WHERE id=2") && s.firmaCambios(false)!=antes,"Se detecta un cambio desde otra ventana SQLite");
            esperar(800);
            comprobar(s.pedidos().front().value("mensajeroLat").toDouble()==-15.8382,"Nueva posición disponible sin reiniciar");
            segunda.close();
        }
        QSqlDatabase::removeDatabase("otraVentana");
        pulsar("Ver detalle");captura("Detalle");pulsar("Ocultar detalle");
        pulsar("Historial");comprobar(!w.centralWidget()->findChild<QWidget*>("rutaHistorial"),"Historial excluye pedidos activos");
        s.ingresar(v.correo,v.clave);w.mostrar();captura("Vendedor");
        rechazar([&]{s.avanzar(id,2,true);},"Un vendedor no entrega pedidos");
        s.entrarMensajero("eva@demo.pe","temporal5");w.mostrar();
        QTimer::singleShot(80,[]{auto d=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());if(d)d->button(QMessageBox::Yes)->click();});
        pulsar("Confirmar entrega");
        rechazar([&]{s.avanzar(id,2,true);},"Entrega irrepetible");
        comprobar(s.eventosPedido(id).size()==4,"Los cuatro estados quedan registrados");
        s.ingresar(c.correo,c.clave);w.mostrar();
        captura("Entregado");
        comprobar(w.centralWidget()->findChild<QWidget*>("retirada"),"Retirada sin ruta al entregar");
        esperar(Tiempos::retirada);captura("InicioLimpio");
        comprobar(w.centralWidget()->findChild<QWidget*>("mapaInicio") && !w.centralWidget()->findChild<QWidget*>("retirada") && !w.centralWidget()->findChild<QProgressBar*>(),"Inicio queda limpio");
        pulsar("Historial");captura("HistorialCliente");
        comprobar(w.centralWidget()->findChild<QWidget*>("rutaHistorial"),"Recorrido final disponible en Historial");
        comprobar(s.basePruebas().uno("SELECT libre FROM mensajeros WHERE id=2").value(0).toBool(),"Disponible después de entregar");
        s.ingresar(v.correo,v.clave);
        s.cambiarActivo(2,false);
        rechazar([&]{s.entrarMensajero("eva@demo.pe","temporal5");},"Baja bloquea el acceso");
        comprobar(s.pedidos().front().value("chofer")=="Eva","La baja conserva la identidad en el historial");
        comprobar(s.cercano(s.flota(tienda,true),cot.origen).value("nombre")=="Leo","Se vuelve a calcular el más cercano tras la baja");
        w.mostrar("Mensajeros");pulsar("Ver retirados (1)");captura("Retirados");pulsar("Reactivar");
        s.basePruebas().ejecutar("DELETE FROM flota WHERE mensajero=1");
        comprobar(s.flota(tienda,true).size()==2,"Compatibilidad con flota sin propietario");
        s.cambiarActivo(1,false);
        comprobar(s.flota(tienda,true).size()==1,"Baja local de conductor antiguo");
        s.ingresar(farmacia.correo,farmacia.clave);
        comprobar(s.flota(s.usuarioId(),true).size()==1,"La baja local respeta las demás tiendas");
        s.ingresar(v.correo,v.clave);
        s.cambiarActivo(1,true);
        comprobar(s.flota(tienda,true).size()==2,"Reactivación de conductor antiguo");
        s.reponer(1,10);
        s.basePruebas().db.close();
        comprobar(s.basePruebas().db.open(), "Reapertura");
        comprobar(s.basePruebas().leer("SELECT * FROM historial").size() == 4 && s.pedidos().front().value("estado").toInt() == 3, "Historial persistente");
        comprobar(s.basePruebas().uno("SELECT libre FROM mensajeros WHERE id=2").value(0).toInt() == 1 && s.basePruebas().uno("SELECT stock FROM productos WHERE id=1").value(0).toInt() == 12, "Liberación y reposición");
        w.mostrar("Historial");
        captura("Historial");
        s.ingresar(c.correo,c.clave);s.agregar(1,1);
        int segundo=s.confirmar(s.cotizar(s.itemsCarrito()));
        s.basePruebas().ejecutar("DELETE FROM recorridos WHERE pedido=?",{segundo});
        s.basePruebas().db.close();exigir(s.basePruebas().db.open(),"Error de reapertura");
        comprobar(s.eventosPedido(segundo).size()==1 && s.pedidos().front().value("estado").toInt()==0,"Reapertura de un pedido sin temporizador");
        s.salir();
        comprobar(s.basePruebas().leer("SELECT * FROM vista_entidades").size()==5,"Listado general de entidades en SQLite");
        comprobar(s.basePruebas().leer("SELECT * FROM vista_ordenes").size()==2,"Listado general de órdenes");
        comprobar(s.basePruebas().leer("SELECT * FROM vista_transacciones").size()==5,"Historial general de transacciones");
        comprobar(s.basePruebas().leer("SELECT name FROM sqlite_master WHERE type='table'").size()==14,"Solo catorce tablas operativas");
        rechazar([&]{s.ejemplos("Practica2026");},"Ejemplos bloqueados en la base normal");
        Registro otro=c;
        otro.correo="otro@ejemplo.test";
        s.registrar(otro);s.ingresar(otro.correo,otro.clave);
        rechazar([&]{s.deserializarArchivo(destino);},"Se rechaza una copia de otra cuenta");
        rechazar([&]{s.detallePedido(segundo);},"No se exponen órdenes privadas entre clientes");
        // Simula la eliminación manual de conductores en un editor SQLite.
        // Las referencias anteriores deben permanecer intactas y nunca asignarse al alta nueva.
        s.ingresar(v.correo,v.clave);
        auto &db=s.basePruebas();
        db.ejecutar("PRAGMA foreign_keys=OFF");
        db.ejecutar("INSERT INTO flota(mensajero,negocio) VALUES(3,?)",{tienda});
        db.ejecutar("INSERT INTO acceso_reparto(mensajero,correo,sal,clave) VALUES(4,'antiguo@demo.pe',X'01',X'02')");
        db.ejecutar("INSERT INTO bajas_locales(negocio,mensajero) VALUES(?,5)",{tienda});
        db.ejecutar("INSERT INTO pedidos(cliente,tienda,mensajero,km,envio,total,estado) "
                    "SELECT cliente,tienda,6,km,envio,total,3 FROM pedidos LIMIT 1");
        db.ejecutar("PRAGMA foreign_keys=ON");
        comprobar(db.uno("PRAGMA foreign_keys").value(0).toInt()==1,"Claves foráneas activas");
        s.mensajero("Pepe","Bici","45FGH",{-15.818675,-70.041105},"pepe@demo.pe","temporal7");
        s.mensajero("Tony","Bici","45GH7",{-15.816145,-70.018789},"tony@demo.pe","temporal8");
        comprobar(db.uno("SELECT id FROM mensajeros WHERE placa='45FGH'").value(0).toInt()==7 &&
                  db.uno("SELECT id FROM mensajeros WHERE placa='45GH7'").value(0).toInt()==8,
                  "Altas consecutivas sin reutilizar IDs de referencias antiguas");
        comprobar(db.uno("SELECT negocio FROM flota WHERE mensajero=7").value(0).toInt()==tienda &&
                  db.uno("SELECT correo FROM acceso_reparto WHERE mensajero=7").value(0).toString()=="pepe@demo.pe" &&
                  db.uno("SELECT COUNT(*) FROM pedidos WHERE mensajero=6").value(0).toInt()==1,
                  "Flota y credenciales nuevas correctas; historial anterior intacto");
        s.entrarMensajero("pepe@demo.pe","temporal7");
        comprobar(s.esMensajero() && s.usuarioId()==7 && s.pedidos().empty(),"El nuevo mensajero puede iniciar sesión sin heredar pedidos");
        comprobar(s.miNegocioReparto().value("id").toInt()==tienda,"El mensajero recién creado conoce su tienda");
        w.mostrar("Inicio");
        comprobar(w.centralWidget()->findChild<QLabel*>("miTiendaReparto"),"Inicio sin entregas muestra la tienda");
        w.mostrar("Mi cuenta");
        comprobar(w.centralWidget()->findChild<QLabel*>("miTiendaReparto"),"Mi cuenta muestra la tienda");

        return 0;
    } catch (QString e) {
        qCritical() << e;
        return 1;
    }
}
