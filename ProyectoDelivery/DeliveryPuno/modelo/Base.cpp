#include "Base.h"
Base::Base(QString ruta) {
    exigir(QSqlDatabase::isDriverAvailable("QSQLITE"), "Falta el controlador QSQLITE del kit de Qt.");
    exigir(QDir().mkpath(QFileInfo(ruta).absolutePath()), "No se pudo crear la carpeta de SQLite.");
    db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName(ruta);
    exigir(db.open(), "No se pudo abrir " + ruta + ". Comprueba permisos de escritura.");
    ejecutar("PRAGMA foreign_keys=ON");
    ejecutar("PRAGMA busy_timeout=3000");
    QFile archivo(":/modelo/tablas.sql");
    exigir(archivo.open(QIODevice::ReadOnly), "Falta el esquema SQL.");
    transaccion([&] {
        for (auto sentencia : QString::fromUtf8(archivo.readAll()).split(';'))
            if (!sentencia.trimmed().isEmpty()) ejecutar(sentencia);
    });
}
QSqlQuery Base::ejecutar(QString sql, QVariantList args) const {
    QSqlQuery q(db);
    if (!q.prepare(sql))
        throw q.lastError().text();
    for (const auto &arg : args)
        q.addBindValue(arg);
    if (!q.exec()) {
        const QString error=q.lastError().text();
        if (error.contains("UNIQUE", Qt::CaseInsensitive)) {
            if(error.contains("mensajeros.placa")) throw QString("La placa o identificador ya está registrado.");
            if(error.contains("acceso_reparto.correo")) throw QString("Ese correo ya está registrado para otro mensajero.");
            if(error.contains("acceso_reparto.mensajero")) throw QString("Este mensajero ya tiene acceso.");
            if(error.contains("cuentas.correo")) throw QString("Ese correo ya está registrado para una cuenta.");
            if(error.contains("productos.tienda") && error.contains("productos.nombre"))
                throw QString("Ya existe un producto con ese nombre en el negocio.");
        }
        throw error;
    }
    return q;
}
Filas Base::leer(QString sql, QVariantList args) const {
    auto q = ejecutar(sql, args);
    Filas filas;
    while (q.next())
        filas.push_back(q.record());
    return filas;
}
Fila Base::uno(QString sql, QVariantList args) const {
    auto q = ejecutar(sql, args);
    exigir(q.next(), "Registro inexistente o sin acceso.");
    return q.record();
}
void Base::transaccion(std::function<void()> operacion) {
    ejecutar("BEGIN IMMEDIATE");
    try {
        operacion();
        ejecutar("COMMIT");
    } catch (...) {
        db.rollback();
        throw;
    }
}
