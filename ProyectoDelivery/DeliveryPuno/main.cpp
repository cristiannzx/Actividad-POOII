#include "mainwindow.h"
#include <memory>
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    try {
#ifdef Q_OS_WIN
        QString archivo = "C:/SQLite/DeliveryPuno.db";
#else
        QString archivo = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/DeliveryPuno.db";
#endif
        const bool practica=app.arguments().contains("--demo");
        std::unique_ptr<QTemporaryDir> tmp;
        if(practica){
            tmp=std::make_unique<QTemporaryDir>();
            exigir(tmp->isValid(),"No se pudo crear la carpeta temporal.");
            archivo=tmp->filePath("Practica.db");
        }
        Sistema sistema(archivo);
        if(practica)sistema.ejemplos("Practica2026");
        MainWindow w(sistema);
        if(practica)w.setWindowTitle("Delivery Puno · Práctica temporal");
        w.show();
        return app.exec();
    } catch (const QString &error) {
        QMessageBox::critical(nullptr, "Delivery Puno", error);
        return 1;
    }
}
