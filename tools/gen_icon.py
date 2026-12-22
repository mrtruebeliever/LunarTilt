#!/usr/bin/env python3
"""Launcher icon: 25x25, four greys like the system icons. The lander on its legs."""
import os
from PIL import Image, ImageDraw
K, D, L, O = (0, 0, 0, 255), (85, 85, 85, 255), (170, 170, 170, 255), (255, 255, 255, 255)
im = Image.new('RGBA', (25, 25), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
for s in (0, 1):                                      # legs
    m = lambda x: 24 - x if s else x
    d.line([(m(7), 14), (m(3), 21)], fill=K, width=4); d.line(sorted([(m(0), 22), (m(6), 22)]), fill=K, width=3)
for s in (0, 1):
    m = lambda x: 24 - x if s else x
    d.line([(m(7), 15), (m(3), 21)], fill=O, width=1); d.line(sorted([(m(1), 22), (m(5), 22)]), fill=O, width=1)
d.polygon([(10, 17), (14, 17), (16, 21), (8, 21)], fill=K); d.polygon([(11, 18), (13, 18), (14, 20), (10, 20)], fill=L)
d.polygon([(4, 11), (20, 11), (21, 13), (21, 16), (19, 18), (5, 18), (3, 16), (3, 13)], fill=K); d.polygon([(5, 12), (19, 12), (20, 14), (18, 17), (6, 17), (4, 14)], fill=L)
d.line([(7, 15), (17, 15)], fill=D)
d.ellipse([5, 0, 19, 12], fill=K); d.ellipse([6, 1, 18, 11], fill=O); d.ellipse([8, 3, 16, 9], fill=K); d.ellipse([9, 4, 15, 8], fill=D); d.rectangle([10, 4, 11, 5], fill=O)
im.save(os.path.dirname(os.path.dirname(os.path.abspath(__file__))) + '/resources/images/menu_icon.png')
