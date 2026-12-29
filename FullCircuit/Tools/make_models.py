"""Makes everything in Content/Models. Needs Blender's Python: pip install bpy scikit-image, then python Tools/make_models.py [car] [kart] [people] [scenery] [places]"""
import importlib
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "models"))
for name in [a for a in sys.argv[1:]] or ["car", "kart", "people", "scenery", "places"]:
    importlib.import_module(name).make()
