#include "AppController.h"
#include "ft/ui/Theme.h"

#include <QApplication>
#include <QFont>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("FinanceTerminal");
    app.setOrganizationName("FinanceTerminal");

    // Crisp monospace for English/numbers + clean sans-serif fallback for Korean
    QFont appFont;
    appFont.setFamilies({"Cascadia Mono", "Malgun Gothic", "Consolas", "sans-serif"});
    appFont.setPixelSize(12);
    appFont.setStyleStrategy(QFont::PreferAntialias);
    app.setFont(appFont);

    app.setStyleSheet(ft::ui::buildBloombergStyleSheet());

    ft::app::AppController controller;
    controller.start();

    return app.exec();
}
