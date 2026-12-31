#include "gallerychecks.h"
#include "importchecks.h"
#include "librarychecks.h"
#include "sharingchecks.h"

#include <QApplication>
#include <QMetaMethod>
#include <QTextStream>
#include <QtTest/QTest>
#include <utility>

/*! Runs all suites or routes named Qt Test functions to their owning suites. */
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi);
    LibraryChecks library;
    GalleryChecks gallery;
    ImportChecks imports;
    SharingChecks sharing;
    const QList<QObject *> suites{&library, &gallery, &imports, &sharing};
    const auto arguments = app.arguments();

    // Discover the slots so adding a check never requires another registration.
    const bool list = arguments.contains("-functions");
    const bool tags = arguments.contains("-datatags");
    QTextStream output(stdout);
    QHash<QString, QObject *> owners;
    for (auto *suite : suites) {
        const auto *meta = suite->metaObject();
        for (int index = meta->methodOffset(); index < meta->methodCount(); ++index) {
            const auto method = meta->method(index);
            if (method.methodType() != QMetaMethod::Slot || method.access() != QMetaMethod::Private)
                continue;
            const auto name = QString::fromLatin1(method.name());
            if (owners.contains(name))
                qFatal("Duplicate test function %s", qPrintable(name));
            owners.insert(name, suite);
            if (list)
                output << method.methodSignature() << '\n';
            else if (tags)
                output << meta->className() << ' ' << name << '\n';
        }
    }
    if (list || tags)
        return 0;

    QStringList options{arguments.first()};
    QList<int> reports;
    QHash<QObject *, QStringList> selected;
    for (int i = 1; i < arguments.size(); ++i) {
        const auto &arg = arguments.at(i);
        if (arg == "-o" && i + 1 < arguments.size()) {
            options << arg << arguments.at(++i);
            if (options.last().section(',', 0, 0) != "-")
                reports.append(options.size() - 1);
        } else if (auto *owner = owners.value(arg.section(':', 0, 0))) {
            selected[owner].append(arg);
        } else {
            options.append(arg);
        }
    }
    int result = 0;
    for (auto *suite : suites) {
        if (!selected.isEmpty() && !selected.contains(suite))
            continue;
        auto args = options + selected.value(suite);
        // Each qExec opens its own report. Keep later suites from overwriting earlier ones.
        if (selected.size() != 1) {
            for (int index : std::as_const(reports)) {
                const auto file = args.at(index).section(',', 0, 0);
                const auto dot = file.lastIndexOf('.');
                const auto suffix = dot > file.lastIndexOf('/') + 1 ? dot : file.size();
                args[index].insert(suffix, "." + QString::fromLatin1(suite->metaObject()->className()));
            }
        }
        QTEST_SET_MAIN_SOURCE_PATH
        result |= QTest::qExec(suite, args);
    }
    return result;
}
