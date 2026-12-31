linux {
    !isEmpty(APP_DISPLAY_NAME): APP_PACKAGE_BRANDING += --display-name $$shell_quote($$APP_DISPLAY_NAME)
    !isEmpty(APP_ICON_PNG): APP_PACKAGE_BRANDING += --icon-file \
        $$shell_quote($$absolute_path($$APP_ICON_PNG, $$_PRO_FILE_PWD_))
}

macx:contains(CONFIG, app_bundle):!isEmpty(APP_DISPLAY_NAME) {
    isEmpty(QMAKE_APPLICATION_BUNDLE_NAME): QMAKE_APPLICATION_BUNDLE_NAME = $$APP_DISPLAY_NAME
    isEmpty(QMAKE_INFO_PLIST) {
        # qmake's default executable placeholder expands to the bundle name.
        # Use TARGET for CFBundleExecutable when the two names differ.
        plist_target = $$replace(TARGET, &, "&amp;")
        plist_target = $$replace(plist_target, <, "&lt;")
        plist_target = $$replace(plist_target, >, "&gt;")
        plist_display_name = $$replace(APP_DISPLAY_NAME, &, "&amp;")
        plist_display_name = $$replace(plist_display_name, <, "&lt;")
        plist_display_name = $$replace(plist_display_name, >, "&gt;")
        plist_template = $$quote($$PWD/app-info.plist.in)
        plist_lines = $$cat($$plist_template, lines)
        plist_lines = $$replace(plist_lines, @APP_TARGET@, $$plist_target)
        plist_lines = $$replace(plist_lines, @APP_DISPLAY_NAME@, $$plist_display_name)
        QMAKE_INFO_PLIST = $$quote($$OUT_PWD/intermediate/app-info.plist)
        !write_file($$QMAKE_INFO_PLIST, plist_lines): error("Could not configure the application Info.plist.")
        QMAKE_INTERNAL_INCLUDED_FILES += $$plist_template
        QMAKE_DISTCLEAN += $$QMAKE_INFO_PLIST

        plist_bundle = $$QMAKE_APPLICATION_BUNDLE_NAME
        !contains(plist_bundle, .*\\.app$): plist_bundle = $${plist_bundle}.app
        plist_destination = $$OUT_PWD
        !isEmpty(DESTDIR): plist_destination = $$absolute_path($$DESTDIR, $$OUT_PWD)
        # Refresh the generated bundle metadata when qmake settings change.
        app_info_plist.target = $$relative_path($$plist_destination/$$plist_bundle/Contents/Info.plist, $$OUT_PWD)
        app_info_plist.depends = $(MAKEFILE) $$QMAKE_INFO_PLIST
        QMAKE_EXTRA_TARGETS += app_info_plist
    }
}
