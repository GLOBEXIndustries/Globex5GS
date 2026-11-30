"""Compatibility import for scripts using the upstream module name."""

if __package__:
    from .Globex5GS import Globex5GS as Open5GS
else:
    from Globex5GS import Globex5GS as Open5GS
