def check(api, settings, value):
    limit = settings["limit"]
    if settings["relation"] == "menor o igual que":
        return value <= limit
    if settings["relation"] == "mayor o igual que":
        return value >= limit
    return value == limit
