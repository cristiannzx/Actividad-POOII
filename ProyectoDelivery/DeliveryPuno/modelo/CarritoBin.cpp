#include "CarritoBin.h"
#include "Base.h"

namespace {
constexpr int maxItems=10000;
constexpr int cabecera=30, suma=32;
QByteArray digest(const QByteArray &b){return QCryptographicHash::hash(b,QCryptographicHash::Sha256);}
}
QByteArray CarritoBin::codificar(int cliente,const QByteArray &huella,const Carrito &items){
    exigir(huella.size()==16 && !items.empty() && items.size()<=maxItems,"Carrito vacío o demasiado grande.");
    QByteArray datos;
    QDataStream out(&datos,QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_5_15);
    out.writeRawData("DPBN",4);
    out << quint16(1) << qint32(cliente);
    out.writeRawData(huella.constData(),16);
    out << quint32(items.size());
    for(auto [producto,n]:items)out << qint32(producto) << qint32(n);
    exigir(out.status()==QDataStream::Ok,"Error al serializar el carrito.");
    return datos+digest(datos);
}
Carrito CarritoBin::decodificar(const QByteArray &datos,int cliente,const QByteArray &huella){
    exigir(datos.size()>=cabecera+suma && datos.size()<=cabecera+suma+8*maxItems,"Tamaño de archivo no válido.");
    const auto cuerpo=datos.left(datos.size()-suma);
    exigir(datos.startsWith("DPBN") && digest(cuerpo)==datos.right(suma),"Archivo incompleto, modificado o incompatible.");
    QDataStream in(cuerpo);
    in.setVersion(QDataStream::Qt_5_15);
    in.skipRawData(4);
    quint16 version=0;
    qint32 propietario=0;
    quint32 total=0;
    in >> version >> propietario;
    QByteArray marca(16,0);
    in.readRawData(marca.data(),16);
    in >> total;
    exigir(version==1 && propietario==cliente && marca==huella,"Versión incompatible o carrito de otra cuenta.");
    exigir(total>0 && total<=maxItems && cuerpo.size()==cabecera+8*int(total),"Cantidad de artículos inválida.");
    Carrito resultado;
    for(quint32 i=0;i<total;++i){
        qint32 producto=0,n=0;
        in >> producto >> n;
        exigir(producto>0 && n>0 && n<=999 && !resultado.count(producto),"Producto duplicado o cantidad inválida.");
        resultado[producto]=n;
    }
    exigir(in.status()==QDataStream::Ok && in.atEnd(),"No se pudo deserializar el carrito.");
    return resultado;
}
void CarritoBin::escribir(QString ruta,const QByteArray &datos){
    exigir(ruta.endsWith(".bin",Qt::CaseInsensitive),"Elige un archivo .bin.");
    QSaveFile archivo(ruta);
    exigir(archivo.open(QIODevice::WriteOnly) && archivo.write(datos)==datos.size() && archivo.commit(),
           "No se pudo guardar "+ruta+". Revisa los permisos y el espacio disponible.");
}
QByteArray CarritoBin::leer(QString ruta){
    QFile archivo(ruta);
    exigir(archivo.open(QIODevice::ReadOnly) && archivo.size()<=cabecera+suma+8*maxItems,"Archivo inaccesible o demasiado grande.");
    return archivo.read(cabecera+suma+8*maxItems+1);
}
