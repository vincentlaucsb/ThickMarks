import QtQuick
import QtWebEngine
import QtWebChannel

WebEngineView {
    id: view
    objectName: "inkWeb"
    property var bridge
    webChannel: WebChannel { id: channel }
    settings.localContentCanAccessRemoteUrls: false
    settings.localContentCanAccessFileUrls: false
    settings.javascriptCanOpenWindows: false
    settings.javascriptCanAccessClipboard: false
    settings.localStorageEnabled: false
    settings.errorPageEnabled: false
    settings.fullScreenSupportEnabled: false
    settings.dnsPrefetchEnabled: false
    settings.navigateOnDropEnabled: false
    onNavigationRequested: request => {
        if (request.url.toString() !== "qrc:///sketch/index.html") request.reject()
    }
    onContextMenuRequested: request => request.accepted = true
    onFileDialogRequested: request => {
        request.accepted = true
        request.dialogReject()
    }
    onNewWindowRequested: request => {}
    onJavaScriptConsoleMessage: (level, message, line, source) => {}
    onBridgeChanged: if (bridge) {
        channel.registerObjects({"sketch":bridge})
        url = "qrc:///sketch/index.html"
    }
}
