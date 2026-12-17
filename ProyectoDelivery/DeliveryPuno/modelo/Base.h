#pragma once
#include <QtSql>
#include <vector>
#include <functional>
#include "Ubicacion.h"
using Fila = QSqlRecord;
using Filas = std::vector<Fila>;
inline void exigir(bool ok, QString motivo) {
    if (!ok)
        throw motivo;
}
inline Ubicacion gps(const Fila &f) {
    return {f.value("lat").toDouble(), f.value("lon").toDouble()};
}
class Base {
public:
    QSqlDatabase db;
    explicit Base(QString ruta);
    QSqlQuery ejecutar(QString sql, QVariantList args = {}) const;
    Filas leer(QString sql, QVariantList args = {}) const;
    Fila uno(QString sql, QVariantList args = {}) const;
    void transaccion(std::function<void()> operacion);
};
