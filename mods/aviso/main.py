def start(api, settings):
    api.ui.toast(settings["message"], "Aviso", duration=float(settings["seconds"]))
