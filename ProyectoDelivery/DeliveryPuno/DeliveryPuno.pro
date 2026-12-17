QT += widgets sql network
CONFIG += c++17
TARGET = DeliveryPuno
INCLUDEPATH += modelo controlador vista
SOURCES += modelo/Entidades.cpp modelo/Ubicacion.cpp modelo/Base.cpp modelo/CarritoBin.cpp controlador/Sistema.cpp vista/Flota.cpp vista/Mapa.cpp vista/mainwindow.cpp
HEADERS += modelo/Entidades.h vista/CuadriculaMapa.h modelo/CarritoBin.h modelo/Tiempos.h modelo/Ubicacion.h modelo/Base.h controlador/Sistema.h vista/Flota.h vista/Mapa.h vista/mainwindow.h
RESOURCES += recursos.qrc
contains(CONFIG, pruebas) {
    CONFIG += console
    DEFINES += DELIVERY_PRUEBAS
    TARGET = ProbarDelivery
    SOURCES += pruebas/pruebas.cpp
} else {
    SOURCES += main.cpp
}
msvc:QMAKE_CXXFLAGS += /utf-8
