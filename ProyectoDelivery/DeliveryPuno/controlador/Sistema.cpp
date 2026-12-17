#include "Sistema.h"
#include "Tiempos.h"
#include "Entidades.h"
#include <QPasswordDigestor>
#include <algorithm>
#include <cmath>
#include <limits>

// Adaptadores SQL -> objetos de dominio. La vista conserva sus registros de presentación.
static Producto objetoProducto(const Fila &f) {
    return {f.value("id").toInt(), f.value("tienda").toInt(), f.value("nombre").toString(),
            f.value("precio").toLongLong(), f.value("stock").toInt()};
}
static Mensajero objetoMensajero(const Fila &f) {
    return {f.value("id").toInt(), f.value("nombre").toString(), gps(f),
            f.value("vehiculo").toString(), f.value("placa").toString(), f.value("libre").toBool()};
}
static Pedido objetoPedido(const Fila &f) {
    return {f.value("id").toInt(), f.value("cliente").toInt(), f.value("tienda").toInt(),
            f.value("mensajero").toInt(), f.value("km").toDouble(), f.value("envio").toLongLong(),
            f.value("total").toLongLong(), static_cast<Pedido::Estado>(f.value("estado").toInt())};
}

static QByteArray derivar(QString clave, QByteArray sal) {
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, clave.toUtf8(), sal, 120000, 32);
}
static void verificarGPS(Ubicacion p) {
    exigir(std::abs(p.getLatitud()) <= 90 && std::abs(p.getLongitud()) <= 180, "Coordenadas fuera de rango.");
}
void Sistema::registrar(Registro r) {
    EntidadGPS titular(0,r.nombre,r.punto);
    verificarGPS(titular.getUbicacion());
    exigir(r.rol == "Cliente" || r.rol == "Vendedor", "Selecciona el tipo de cuenta.");
    exigir(!titular.getNombre().trimmed().isEmpty() && !r.direccion.trimmed().isEmpty(), "Completa el nombre y la dirección.");
    exigir(QRegularExpression(R"(^[^@\s]+@[^@\s]+\.[^@\s]+$)").match(r.correo).hasMatch(), "Revisa el correo electrónico.");
    exigir(QRegularExpression("^[+0-9 ]{7,18}$").match(r.telefono).hasMatch() && r.telefono.count(QRegularExpression("[0-9]")) >= 7, "Revisa el teléfono.");
    exigir(r.clave.trimmed().size() >= 8, "Usa una contraseña de al menos 8 caracteres.");
    QByteArray sal;
    for (int i = 0; i < 16; i++)
        sal.append(char(QRandomGenerator::system()->generate() & 255));
    auto hash = derivar(r.clave, sal);
    base.transaccion([&] {
        int uid = base.ejecutar("INSERT INTO cuentas(rol,nombre,correo,sal,clave,telefono,direccion,lat,lon) VALUES(?,?,?,?,?,?,?,?,?)",
        {r.rol, titular.getNombre(), r.correo.toLower(), sal, hash, r.telefono, r.direccion, titular.getUbicacion().getLatitud(), titular.getUbicacion().getLongitud()}).lastInsertId().toInt();
        if (r.rol == "Vendedor") {
            Negocio local(uid,r.negocio,r.punto,r.tipo);
            exigir(local.datosValidos(), "Completa el nombre y el tipo de negocio.");
            base.ejecutar("INSERT INTO negocios VALUES(?,?,?)", {local.getId(), local.getNombre(), local.getTipo()});
            if(!r.foto.isEmpty())
                base.ejecutar("INSERT INTO imagenes_negocio VALUES(?,?)",{uid,r.foto});
        }
    });
}
void Sistema::fotoNegocio(QByteArray foto) {
    exigir(vendedor,"Solo el vendedor puede cambiar la imagen.");
    if(foto.isEmpty())base.ejecutar("DELETE FROM imagenes_negocio WHERE negocio=?",{id});
    else base.ejecutar("INSERT OR REPLACE INTO imagenes_negocio VALUES(?,?)",{id,foto});
}
QString Sistema::rutaCarrito() const{
    exigir(id>0 && !vendedor && !repartidor,"Debes ingresar como cliente.");
    return QFileInfo(rutaBase()).absolutePath()+"/Carritos/cliente_"+QString::number(id)+".bin";
}
void Sistema::guardarCarrito(){
    const QString ruta=rutaCarrito();
    if(carrito.empty()){cancelarCompra();return;}
    QByteArray datos=serializar();
    exigir(QDir().mkpath(QFileInfo(ruta).absolutePath()),"No se pudo crear la carpeta Carritos.");
    base.transaccion([&]{
        base.ejecutar("INSERT OR REPLACE INTO carritos VALUES(?,?)",{id,datos});
        CarritoBin::escribir(ruta,datos);
    });
    aviso.clear();
}
void Sistema::retirarBorrador(){
    QString ruta=rutaCarrito();
    aviso.clear();
    if(QFile::exists(ruta) && !QFile::remove(ruta))
        aviso="No se pudo retirar el archivo anterior. El borrador ya está inactivo.";
}
void Sistema::cancelarCompra(){
    rutaCarrito();
    base.ejecutar("DELETE FROM carritos WHERE cliente=?",{id});
    carrito.clear();
    retirarBorrador();
}
void Sistema::serializarArchivo(QString ruta)const{
    exigir(QFileInfo(ruta).absolutePath()!=QFileInfo(rutaCarrito()).absolutePath(),"Guarda tu copia fuera de la carpeta de borradores automáticos.");
    CarritoBin::escribir(ruta,serializar());
}
void Sistema::deserializarArchivo(QString ruta){
    auto anterior=carrito;
    try{
        restaurar(CarritoBin::leer(ruta));
        guardarCarrito();
    }catch(...){carrito.swap(anterior);throw;}
}
void Sistema::ingresar(QString correo, QString clave) {
    auto datos = base.leer("SELECT * FROM cuentas WHERE correo=?", {correo.toLower()});
    exigir(!datos.empty() && derivar(clave, datos.front().value("sal").toByteArray()) == datos.front().value("clave").toByteArray(), "Correo o contraseña incorrectos.");
    salir();
    huella=QCryptographicHash::hash(datos.front().value("sal").toByteArray(),QCryptographicHash::Sha256).left(16);
    id = datos.front().value("id").toInt();
    vendedor = datos.front().value("rol") == "Vendedor";
    if(!vendedor){
        auto borrador=base.leer("SELECT contenido FROM carritos WHERE cliente=?",{id});
        if(!borrador.empty()){
            const auto copia=borrador.front().value(0).toByteArray();
            try{
                if(copia.startsWith("DPBN")){
                    QByteArray disco;
                    try{disco=CarritoBin::leer(rutaCarrito());}catch(const QString &){}
                    if(disco==copia)restaurar(disco);
                    else{
                        restaurar(copia);
                        guardarCarrito();
                        aviso="Se recuperó el archivo .bin desde la copia de SQLite.";
                    }
                }else{
                    migrarJson(copia);
                    guardarCarrito();
                    aviso="Tu carrito anterior se convirtió a .bin.";
                }
            }catch(const QString &error){aviso="Borrador pendiente. "+error;}
        }
    }
}
void Sistema::salir() {
    huella.clear();aviso.clear();
    repartidor=false;
    id = 0;
    vendedor = false;
    carrito.clear();
}
// Solo se ofrece recuperar un registro retirado del negocio actual.
// Si tiene acceso, el correo debe coincidir; nunca se apropia de otra cuenta.
bool Sistema::puedeReactivarRegistro(QString placa, QString correo) const {
    exigir(vendedor && id>0, "Se necesita una cuenta de vendedor.");
    return !base.leer("SELECT m.id FROM mensajeros m JOIN flota f ON f.mensajero=m.id "
        "LEFT JOIN acceso_reparto a ON a.mensajero=m.id "
        "WHERE m.placa=? COLLATE NOCASE AND f.negocio=? AND f.activo=0 AND m.libre=1 "
        "AND (a.mensajero IS NULL OR a.correo=? COLLATE NOCASE) "
        "AND NOT EXISTS(SELECT 1 FROM pedidos p WHERE p.mensajero=m.id AND p.estado<3)",
        {placa.trimmed().toUpper(),id,correo.trimmed().toLower()}).empty();
}
// Llamar dentro de BEGIN IMMEDIATE: una base antigua puede conservar referencias
// a mensajeros borrados desde un editor SQLite con foreign_keys desactivado.
// No reutilizar esos IDs: asociaría el nuevo conductor a datos de otra persona.
static int nuevoCodigoMensajero(const Base &base) {
    const auto maximo = base.uno("SELECT MAX(codigo) FROM (SELECT 0 AS codigo "
        "UNION ALL SELECT id FROM mensajeros UNION ALL SELECT mensajero FROM flota "
        "UNION ALL SELECT mensajero FROM acceso_reparto UNION ALL SELECT mensajero FROM bajas_locales "
        "UNION ALL SELECT mensajero FROM pedidos)").value(0).toLongLong();
    exigir(maximo < std::numeric_limits<int>::max(), "No quedan identificadores de mensajero disponibles.");
    return static_cast<int>(maximo + 1);
}
void Sistema::mensajero(QString nombre, QString vehiculo, QString placa, Ubicacion p,QString correo,QString clave,bool reactivar) {
    Mensajero nuevo(0,nombre.trimmed(),p,vehiculo.trimmed(),placa.trimmed().toUpper(),true);
    exigir(vendedor && id>0, "Se necesita una cuenta de vendedor.");
    verificarGPS(nuevo.getUbicacion());
    exigir(nuevo.datosValidos(), "Completa los datos del mensajero.");
    correo=correo.trimmed().toLower();
    exigir(QRegularExpression(R"(^[^@\s]+@[^@\s]+\.[^@\s]+$)").match(correo).hasMatch(),"Revisa el correo del mensajero.");
    exigir(clave.trimmed().size()>=8,"La contraseña requiere al menos 8 caracteres.");
    base.transaccion([&]{
        auto existentes=base.leer("SELECT m.id,f.negocio,f.activo,a.correo FROM mensajeros m "
            "LEFT JOIN flota f ON f.mensajero=m.id LEFT JOIN acceso_reparto a ON a.mensajero=m.id "
            "WHERE m.placa=? COLLATE NOCASE",{nuevo.getPlaca()});
        if(!existentes.empty()){
            const auto &registro=existentes.front();
            int codigo=registro.value("id").toInt();
            const bool propio=registro.value("negocio").toInt()==id;
            const bool retirado=propio && !registro.value("activo").toBool();
            if(retirado){
                exigir(puedeReactivarRegistro(nuevo.getPlaca(),correo),
                    "La placa corresponde a un mensajero retirado de tu negocio. Usa su correo original y verifica que esté libre, o entra en Ver retirados.");
                exigir(reactivar,"Este mensajero está retirado. Confirma su reactivación o usa Ver retirados.");
                exigir(base.leer("SELECT 1 FROM acceso_reparto WHERE correo=? COLLATE NOCASE AND mensajero<>?",{correo,codigo}).empty(),
                    "El correo ya pertenece a otro mensajero. Usa otro correo.");
                // Conservar identidad e historial. Solo se actualizan GPS y acceso.
                cambiarActivo(codigo,true);
                base.ejecutar("UPDATE mensajeros SET lat=?,lon=? WHERE id=?",{p.getLatitud(),p.getLongitud(),codigo});
                if(registro.value("correo").isNull()) crearAcceso(codigo,correo,clave);
                else {
                    QByteArray sal;
                    for(int i=0;i<16;++i)sal.append(char(QRandomGenerator::system()->generate() & 255));
                    base.ejecutar("UPDATE acceso_reparto SET sal=?,clave=?,actualizado=datetime('now','localtime') WHERE mensajero=?",
                        {sal,derivar(clave,sal),codigo});
                }
                return;
            }
            exigir(false,propio?"La placa ya está registrada en tu flota. No necesitas crear otro mensajero.":
                "La placa ya pertenece a otro registro de mensajero. Usa una placa o identificador diferente.");
        }
        exigir(!reactivar,"El registro retirado ya cambió. Vuelve a abrir el formulario.");
        exigir(base.leer("SELECT 1 FROM acceso_reparto WHERE correo=? COLLATE NOCASE",{correo}).empty(),
            "El correo ya está registrado para un mensajero. Usa otro correo o reactiva el registro anterior desde Ver retirados.");
        const int codigo=nuevoCodigoMensajero(base);
        base.ejecutar("INSERT INTO mensajeros(id,nombre,vehiculo,placa,lat,lon) VALUES(?,?,?,?,?,?)",
          {codigo,nuevo.getNombre(),nuevo.getVehiculo(),nuevo.getPlaca(),nuevo.getUbicacion().getLatitud(),nuevo.getUbicacion().getLongitud()});
        base.ejecutar("INSERT INTO flota(mensajero,negocio) VALUES(?,?)",{codigo,id});
        crearAcceso(codigo,correo,clave);
    });
}
void Sistema::cambiarActivo(int codigo,bool activo){
    exigir(vendedor,"Se necesita una cuenta de vendedor.");
    // Las bajas de conductores compartidos se aplican solo a la tienda actual.
    if(base.leer("SELECT 1 FROM flota WHERE mensajero=?",{codigo}).empty()){
        QString sql=activo?
            "DELETE FROM bajas_locales WHERE negocio=? AND mensajero=?":
            "INSERT OR IGNORE INTO bajas_locales(negocio,mensajero) SELECT ?,id FROM mensajeros "
            "WHERE id=? AND libre=1 AND NOT EXISTS(SELECT 1 FROM flota WHERE mensajero=mensajeros.id) "
            "AND NOT EXISTS(SELECT 1 FROM pedidos WHERE mensajero=mensajeros.id AND estado<3)";
        exigir(base.ejecutar(sql,{id,codigo}).numRowsAffected()==1,"El mensajero ya cambió de estado o está ocupado.");
        return;
    }
    auto q=base.ejecutar("UPDATE flota SET activo=? WHERE mensajero=? AND negocio=? AND activo<>? "
        "AND EXISTS(SELECT 1 FROM mensajeros WHERE id=? AND libre=1) "
        "AND NOT EXISTS(SELECT 1 FROM pedidos WHERE mensajero=? AND estado<3)",
        {int(activo),codigo,id,int(activo),codigo,codigo});
    exigir(q.numRowsAffected()==1,"Comprueba que pertenezca a tu negocio, esté libre y no tenga pedidos activos.");
}
Filas Sistema::flota(int negocio,bool soloLibres)const{
    exigir(id && !repartidor && (soloLibres || (vendedor && id==negocio)),"No puedes administrar esta flota.");
    QString sql="SELECT m.*,a.correo acceso,f.negocio,p.id pedido,r.inicio,t.lat tiendaLat,t.lon tiendaLon,"
         "c.lat finLat,c.lon finLon FROM mensajeros m LEFT JOIN flota f ON f.mensajero=m.id "
         "LEFT JOIN acceso_reparto a ON a.mensajero=m.id LEFT JOIN pedidos p ON p.mensajero=m.id AND p.estado<3 "
         "LEFT JOIN recorridos r ON r.pedido=p.id LEFT JOIN cuentas c ON c.id=p.cliente "
         "LEFT JOIN cuentas t ON t.id=p.tienda WHERE (f.negocio=? OR f.negocio IS NULL) "
         "AND coalesce(f.activo,1)=1 AND NOT EXISTS(SELECT 1 FROM bajas_locales b WHERE b.mensajero=m.id AND b.negocio=? AND f.negocio IS NULL) ";
    if(soloLibres)sql+="AND a.mensajero IS NOT NULL AND m.libre=1 AND p.id IS NULL ";
    else sql+="AND (p.id IS NULL OR p.tienda=f.negocio OR (f.negocio IS NULL AND p.tienda=?)) ";
    return base.leer(sql+"ORDER BY m.libre DESC,m.id",soloLibres?QVariantList{negocio,negocio}:QVariantList{negocio,negocio,negocio});
}
Fila Sistema::cercano(const Filas &libres,Ubicacion origen) const{
    if(libres.empty())return {};
    auto it=std::min_element(libres.begin(),libres.end(),[&](const Fila &a,const Fila &b){
        return objetoMensajero(a).distanciaA(origen)<objetoMensajero(b).distanciaA(origen);
    });
    return *it;
}
void Sistema::producto(QString nombre, int precio, int stock, QByteArray foto) {
    Producto nuevo(0,id,nombre,precio,stock);
    exigir(vendedor && nuevo.datosValidos(), "Revisa nombre, precio y existencias.");
    base.ejecutar("INSERT INTO productos(tienda,nombre,precio,stock,foto) VALUES(?,?,?,?,?)",
        {nuevo.getTienda(), nuevo.getNombre(), nuevo.getPrecio(), nuevo.getStock(), foto});
}
void Sistema::reponer(int codigo, int unidades) {
    exigir(vendedor && unidades > 0, "Cantidad incorrecta.");
    exigir(base.ejecutar("UPDATE productos SET stock=stock+? WHERE id=? AND tienda=? AND stock BETWEEN 0 AND 1000000000-?", {unidades, codigo, id, unidades}).numRowsAffected() == 1, "No se pudo reponer el producto.");
}
void Sistema::agregar(int codigo, int cambio) {
    exigir(id > 0 && !repartidor && !vendedor, "Solo el cliente modifica su carrito.");
    Carrito copia = carrito;
    copia[codigo] += cambio;
    if (copia[codigo] <= 0)
        copia.erase(codigo);
    if (cambio > 0)
        cotizar(copia);
    carrito.swap(copia);
    try {guardarCarrito();} catch (...) {carrito.swap(copia);throw;}
}
// Los importes se expresan en céntimos. El envío se redondea una sola vez.
Cotizacion Sistema::cotizar(const Carrito &items)const {
    exigir(id && !repartidor && !vendedor && !items.empty(), "El carrito está vacío.");
    Cotizacion c;
    c.cantidades = items;
    for (auto [codigo, n] : items) {
        auto f = base.uno("SELECT id,tienda,nombre,precio,stock FROM productos WHERE id=?", {codigo});
        Producto producto = objetoProducto(f);
        exigir(!c.tienda || producto.getTienda() == c.tienda, "Haz un pedido por negocio. Termina o vacía tu carrito primero.");
        exigir(producto.cantidadDisponible(n), "Cantidad no disponible para " + producto.getNombre() + ". Máximo 999 por producto.");
        c.tienda = producto.getTienda();
        c.subtotal += producto.importe(n);
        c.productos.push_back(f);
    }
    auto local = base.uno("SELECT n.id,n.nombre,n.tipo,c.lat,c.lon FROM negocios n JOIN cuentas c ON n.id=c.id WHERE n.id=?", {c.tienda});
    auto comprador = base.uno("SELECT id,nombre,direccion,lat,lon FROM cuentas WHERE id=?", {id});
    Negocio negocio(local.value("id").toInt(),local.value("nombre").toString(),gps(local),local.value("tipo").toString());
    Cliente cliente(comprador.value("id").toInt(),comprador.value("nombre").toString(),gps(comprador),comprador.value("direccion").toString());
    c.origen = negocio.getUbicacion();
    c.destino = cliente.getUbicacion();
    c.km = negocio.distanciaAlCliente(cliente);
    c.envio = negocio.tarifaEntrega(cliente);
    return c;
}
int Sistema::confirmar(const Cotizacion &vista,int propuesto) {

    int pedido = 0;
    base.transaccion([&] {
        auto c = cotizar(carrito);
        exigir(c.tienda == vista.tienda &&c.subtotal == vista.subtotal &&c.envio == vista.envio, "Actualiza el carrito antes de confirmar.");
        exigir(c.cantidades == vista.cantidades && c.productos.size() == vista.productos.size(), "Actualiza el carrito antes de confirmar.");
        for (size_t i = 0; i < c.productos.size(); ++i) {
            const auto &a = c.productos[i];
            const auto &b = vista.productos[i];
            exigir(a.value("id") == b.value("id") && a.value("precio") == b.value("precio"), "Cambió el detalle del carrito. Revisa la compra.");
        }
        auto libres=flota(c.tienda,true);
        exigir(!libres.empty(),"No hay mensajeros libres para este negocio. Conservamos tu carrito.");
        Mensajero conductor = objetoMensajero(cercano(libres,c.origen));
        exigir(conductor.estaLibre(),"El mensajero ya no está disponible.");
        int m=conductor.getId();
        exigir(!propuesto||m==propuesto,"Cambió la disponibilidad. Revisa el nuevo mensajero antes de confirmar.");
        base.ejecutar("UPDATE mensajeros SET libre=0 WHERE id=?", {m});
        Pedido nuevo(0,id,c.tienda,m,c.km,c.envio,c.subtotal+c.envio);
        pedido = base.ejecutar("INSERT INTO pedidos(cliente,tienda,mensajero,km,envio,total) VALUES(?,?,?,?,?,?)",
            {nuevo.getCliente(), nuevo.getNegocio(), nuevo.getMensajero(), nuevo.getKm(), nuevo.getEnvio(), nuevo.getTotal()}).lastInsertId().toInt();
        for (auto &f : c.productos) {
            int p = f.value("id")
            .toInt(), n = carrito.at(p);
            base.ejecutar("INSERT INTO detalle VALUES(?,?,?,?)", {pedido, p, n, f.value("precio")});
            base.ejecutar("UPDATE productos SET stock=stock-? WHERE id=? AND stock>=0", {n, p});
        }
        base.ejecutar("INSERT INTO historial(pedido,estado) VALUES(?,0)", {pedido});
        base.ejecutar("INSERT INTO recorridos VALUES(?,?)",{pedido,QDateTime::currentMSecsSinceEpoch()});
        base.ejecutar("DELETE FROM carritos WHERE cliente=?",{id});
    });
    carrito.clear();
    retirarBorrador();
    return pedido;
}
void Sistema::crearAcceso(int codigo,QString correo,QString clave){
    correo=correo.trimmed().toLower();
    exigir(QRegularExpression(R"(^[^@\s]+@[^@\s]+\.[^@\s]+$)").match(correo).hasMatch(),"Revisa el correo del mensajero.");
    exigir(clave.trimmed().size()>=8,"La contraseña requiere al menos 8 caracteres.");
    QByteArray sal;
    for(int i=0;i<16;++i)sal.append(char(QRandomGenerator::system()->generate() & 255));
    base.ejecutar("INSERT INTO acceso_reparto(mensajero,correo,sal,clave) VALUES(?,?,?,?)",
                  {codigo,correo,sal,derivar(clave,sal)});
}
void Sistema::habilitar(int codigo,QString correo,QString clave){
    exigir(vendedor,"Solo el vendedor puede habilitar el acceso.");
    base.transaccion([&]{
        // El dueño habilita sus registros antiguos. Una flota sin propietario
        // solo se puede recuperar desde el negocio que tenga un pedido activo.
        base.uno("SELECT m.id FROM mensajeros m LEFT JOIN flota f ON m.id=f.mensajero "
                 "WHERE m.id=? AND (f.negocio=? OR (f.negocio IS NULL AND EXISTS "
                 "(SELECT 1 FROM pedidos WHERE mensajero=m.id AND tienda=? AND estado<3)))",{codigo,id,id});
        crearAcceso(codigo,correo,clave);
    });
}
void Sistema::entrarMensajero(QString correo,QString clave){
    auto filas=base.leer("SELECT a.* FROM acceso_reparto a LEFT JOIN flota f ON f.mensajero=a.mensajero "
                         "WHERE a.correo=? AND coalesce(f.activo,1)=1",{correo.trimmed().toLower()});
    exigir(!filas.empty() && derivar(clave,filas.front().value("sal").toByteArray())==filas.front().value("clave").toByteArray(),
           "Acceso incorrecto o mensajero retirado.");
    salir();
    id=filas.front().value("mensajero").toInt();
    repartidor=true;
}
void Sistema::validarRepartidor()const{
    exigir(repartidor && id>0,"Solo el mensajero puede registrar este cambio.");
    base.uno("SELECT a.mensajero FROM acceso_reparto a LEFT JOIN flota f ON f.mensajero=a.mensajero "
             "WHERE a.mensajero=? AND coalesce(f.activo,1)=1",{id});
}
void Sistema::ubicar(Ubicacion punto){
    verificarGPS(punto);
    base.transaccion([&]{
        validarRepartidor();
        base.ejecutar("UPDATE mensajeros SET lat=?,lon=? WHERE id=?",{punto.getLatitud(),punto.getLongitud(),id});
        base.ejecutar("UPDATE acceso_reparto SET actualizado=datetime('now','localtime') WHERE mensajero=?",{id});
    });
}
void Sistema::avanzar(int pedido,int esperado,bool recogido){
    base.transaccion([&]{
        validarRepartidor();
        auto f=base.uno("SELECT p.*, cr.recogido,t.lat,t.lon,c.lat destinoLat,c.lon destinoLon "
            "FROM pedidos p JOIN cuentas t ON t.id=p.tienda JOIN cuentas c ON c.id=p.cliente "
            "LEFT JOIN control_reparto cr ON cr.pedido=p.id WHERE p.id=? AND p.mensajero=? AND p.estado<3",{pedido,id});
        Pedido orden = objetoPedido(f);
        int e=orden.getEstado();
        exigir(e==esperado && recogido==!f.value("recogido").isNull(),"Ya cambió el pedido. Vuelve a abrir tu bandeja.");
        base.ejecutar("INSERT OR IGNORE INTO control_reparto(pedido) VALUES(?)",{pedido});
        if(e==Pedido::Preparando && !recogido){
            base.ejecutar("UPDATE control_reparto SET recogido=datetime('now','localtime') WHERE pedido=?",{pedido});
            base.ejecutar("UPDATE mensajeros SET lat=?,lon=? WHERE id=?",{f.value("lat"),f.value("lon"),id});
        }else{
            exigir(orden.avanzar(recogido),"No se puede avanzar el estado del pedido.");
            int siguiente=orden.getEstado();
            base.ejecutar("UPDATE pedidos SET estado=? WHERE id=?",{siguiente,orden.getId()});
            base.ejecutar("INSERT INTO historial(pedido,estado) VALUES(?,?)",{orden.getId(),siguiente});
            if(orden.getEstado()==Pedido::Entregado){
                base.ejecutar("UPDATE control_reparto SET fin=? WHERE pedido=?",{QDateTime::currentMSecsSinceEpoch(),pedido});
                base.ejecutar("UPDATE mensajeros SET libre=1,lat=?,lon=? WHERE id=?",{f.value("destinoLat"),f.value("destinoLon"),id});
            }
        }
        if(e==Pedido::EnCamino || (e==Pedido::Preparando && !recogido))
            base.ejecutar("UPDATE acceso_reparto SET actualizado=datetime('now','localtime') WHERE mensajero=?",{id});
    });
}
Filas Sistema::pedidos()const {
    exigir(id > 0, "Inicia sesión.");
    if(repartidor)validarRepartidor();
    return base.leer(QString("SELECT p.*,r.inicio,cr.recogido,cr.fin,a.actualizado,n.nombre negocio,c.nombre comprador,c.direccion destino,c.telefono contacto,t.direccion origen,m.nombre chofer,m.lat mensajeroLat,m.lon mensajeroLon,m.vehiculo,m.placa,c.lat,c.lon,t.lat lat0,t.lon lon0 FROM pedidos p LEFT JOIN recorridos r ON r.pedido=p.id JOIN cuentas c ON c.id=p.cliente JOIN negocios n ON n.id=p.tienda JOIN cuentas t ON t.id=n.id JOIN mensajeros m ON m.id=p.mensajero LEFT JOIN control_reparto cr ON cr.pedido=p.id LEFT JOIN acceso_reparto a ON a.mensajero=m.id WHERE p.%1=? ORDER BY p.id DESC").arg(repartidor ? "mensajero" : vendedor ? "tienda" : "cliente"), {id});
}
QByteArray Sistema::serializar()const {
    cotizar(carrito);
    return CarritoBin::codificar(id,huella,carrito);
}
void Sistema::restaurar(QByteArray datos){
    rutaCarrito();
    auto tmp=CarritoBin::decodificar(datos,id,huella);
    cotizar(tmp);
    carrito.swap(tmp);
}
// Solo se usa para convertir los borradores de la edición anterior.
void Sistema::migrarJson(QByteArray json){
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(json, &error);
    exigir(error.error == QJsonParseError::NoError && doc.isObject(), "JSON inválido.");
    auto obj = doc.object();
    exigir(obj["items"].isArray(), "Falta la lista de productos.");
    exigir(obj["version"].toInt() == 1 && obj["cliente"].toInt() == id, "Archivo inválido o de otro cliente.");
    Carrito tmp;
    for (auto v : obj["items"].toArray()) {
        exigir(v.isObject(), "Producto inválido.");
        int p = v.toObject()["producto"].toInt();
        exigir(p > 0 && !tmp.count(p), "Producto inválido o repetido.");
        tmp[p] = v.toObject()["cantidad"].toInt();
    }
    cotizar(tmp);
    carrito = tmp;
}

// Consultas de presentación: la vista no conoce SQL ni accede a Base.
QString Sistema::rutaBase() const { return base.db.databaseName(); }
Fila Sistema::perfil() const {
    exigir(id > 0, "Inicia sesión.");
    if(repartidor){
        validarRepartidor();
        return base.uno("SELECT m.*,a.correo,a.actualizado,'Mensajero' rol FROM mensajeros m "
                        "JOIN acceso_reparto a ON a.mensajero=m.id WHERE m.id=?",{id});
    }
    return base.uno("SELECT id,rol,nombre,correo,telefono,direccion,lat,lon FROM cuentas WHERE id=?", {id});
}
QString Sistema::firmaCambios(bool flotaOCarrito) const {
    if (!id) return {};
    Q_UNUSED(flotaOCarrito)
    // data_version detecta confirmaciones de las otras ventanas de SQLite.
    return base.uno("PRAGMA data_version").value(0).toString()+"/"+
           base.uno("SELECT total_changes()").value(0).toString();
}
Fila Sistema::fichaNegocio(int codigo) const {
    exigir(id > 0, "Inicia sesión.");
    return base.uno("SELECT n.nombre,n.tipo,c.direccion,i.foto FROM negocios n JOIN cuentas c ON n.id=c.id LEFT JOIN imagenes_negocio i ON i.negocio=n.id WHERE n.id=?", {codigo});
}
Fila Sistema::miNegocioReparto() const {
    validarRepartidor();
    // La tienda se obtiene de la flota de la sesión, nunca de un ID de la vista.
    auto locales=base.leer("SELECT n.id,n.nombre,n.tipo,c.direccion,c.lat,c.lon "
        "FROM flota f JOIN negocios n ON n.id=f.negocio JOIN cuentas c ON c.id=n.id "
        "WHERE f.mensajero=? AND f.activo=1",{id});
    return locales.empty()?Fila{}:locales.front();
}
Filas Sistema::directorio() const {
    exigir(id > 0 && !repartidor && !vendedor, "Solo los clientes consultan el directorio.");
    return base.leer("SELECT n.id,n.nombre,n.tipo,c.direccion,i.foto,"
        "(SELECT count(*) FROM productos p WHERE p.tienda=n.id AND stock<>0) disponibles "
        "FROM negocios n JOIN cuentas c ON c.id=n.id LEFT JOIN imagenes_negocio i ON i.negocio=n.id "
        "ORDER BY disponibles>0 DESC,n.nombre COLLATE NOCASE");
}
Filas Sistema::catalogo(int negocio) const {
    exigir(id > 0, "Inicia sesión.");
    int local = vendedor ? id : negocio;
    QString condicion = vendedor ? "p.tienda=?" : local ? "p.stock<>0 AND p.tienda=?" : "p.stock<>0";
    return base.leer("SELECT p.*,n.nombre local,n.tipo FROM productos p JOIN negocios n ON n.id=p.tienda WHERE " + condicion + " ORDER BY n.nombre,p.id DESC", local ? QVariantList{local} : QVariantList{});
}
Filas Sistema::retirados() const {
    exigir(id > 0 && vendedor, "Solo el vendedor administra su flota.");
    return base.leer("SELECT m.* FROM mensajeros m LEFT JOIN flota f ON f.mensajero=m.id WHERE (f.negocio=? AND f.activo=0) OR (f.negocio IS NULL AND EXISTS(SELECT 1 FROM bajas_locales b WHERE b.negocio=? AND b.mensajero=m.id)) ORDER BY m.nombre", {id,id});
}
Fila Sistema::fichaProducto(int codigo) const {
    exigir(id > 0, "Inicia sesión.");
    return base.uno("SELECT id,tienda,nombre,precio,stock FROM productos WHERE id=?", {codigo});
}
void Sistema::exigirPedidoPropio(int codigo) const {
    if(repartidor)validarRepartidor();
    exigir(id > 0, "Inicia sesión.");
    exigir(!base.leer(QString("SELECT id FROM pedidos WHERE id=? AND %1=?").arg(repartidor ? "mensajero" : vendedor ? "tienda" : "cliente"), {codigo,id}).empty(), "Pedido inexistente o sin acceso.");
}
Filas Sistema::eventosPedido(int codigo) const {
    exigirPedidoPropio(codigo);
    return base.leer("SELECT * FROM historial WHERE pedido=? ORDER BY estado", {codigo});
}
Filas Sistema::detallePedido(int codigo) const {
    exigirPedidoPropio(codigo);
    return base.leer("SELECT d.cantidad,d.precio,p.nombre FROM detalle d JOIN productos p ON p.id=d.producto WHERE pedido=?", {codigo});
}
Filas Sistema::clientesNegocio() const {
    exigir(id > 0 && vendedor, "Solo el vendedor consulta sus clientes.");
    return base.leer("SELECT DISTINCT c.nombre,c.telefono FROM cuentas c JOIN pedidos p ON p.cliente=c.id WHERE p.tienda=?", {id});
}

void Sistema::ejemplos(QString clave){
    exigir(!id && QFileInfo(rutaBase()).fileName()=="Practica.db","Usa una base temporal para los ejemplos.");
    exigir(clave.trimmed().size()>=8,"Elige una clave de práctica de 8 caracteres como mínimo.");
    base.transaccion([&]{
        exigir(base.leer("SELECT id FROM cuentas UNION ALL SELECT id FROM mensajeros").empty(),
               "La demostración requiere una base sin registros. Se conservaron tus datos.");
        auto usuario=[&](QString rol,QString nombre,QString correo,QString telefono,QString direccion,double lat,double lon){
            QByteArray sal;
            for(int i=0;i<16;++i)sal.append(char(QRandomGenerator::system()->generate()&255));
            return base.ejecutar("INSERT INTO cuentas(rol,nombre,correo,sal,clave,telefono,direccion,lat,lon) VALUES(?,?,?,?,?,?,?,?,?)",
                {rol,nombre,correo,sal,derivar(clave,sal),telefono,direccion,lat,lon}).lastInsertId().toInt();
        };
        int local=usuario("Vendedor","Lucía","tienda@demo.test","900000001","Plaza de Armas",-15.84,-70.025);
        usuario("Cliente","Alex","cliente@demo.test","900000002","Av. El Sol",-15.837,-70.016);
        base.ejecutar("INSERT INTO negocios VALUES(?,?,?)",{local,"La esquina","Restaurante"});
        base.ejecutar("INSERT INTO productos(tienda,nombre,precio,stock) VALUES(?,?,1500,4),(?,?,550,-1)",
                      {local,"Hamburguesa clásica",local,"Papas rústicas"});
        auto chofer=[&](QString nombre,QString placa,QString correo,double lat,double lon){
            const int m=nuevoCodigoMensajero(base);
            base.ejecutar("INSERT INTO mensajeros(id,nombre,vehiculo,placa,lat,lon) VALUES(?,?,?,?,?,?)",
                    {m,nombre,"Moto",placa,lat,lon});
            base.ejecutar("INSERT INTO flota(mensajero,negocio) VALUES(?,?)",{m,local});
            crearAcceso(m,correo,clave);
        };
        chofer("Eva","DEMO-1","eva@demo.test",-15.842,-70.028);
        chofer("Leo","DEMO-2","leo@demo.test",-15.8375,-70.016);
    });
}
