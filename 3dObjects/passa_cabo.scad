
xBase = 5;
yBase = 5;
hBase = 2;

xPeh = 2;
yPeh = 5;
xTopo = 6;


rotate([90,0,0]){ //rotação para impressão
    
    translate([0, 0, 0])
    cube([xBase,yBase, hBase ]);

    translate([xBase-xPeh,0,0])
    cube([xPeh, yBase, yPeh ]);

    translate([xBase+xTopo,0,0])
    cube([xPeh, yBase, yPeh ]);

    translate([xBase+xTopo, 0, 0])
    cube([xBase,yBase, hBase ]);

    translate([xBase, 0, yPeh-hBase])
    cube([xTopo,yBase, hBase ]);
}
    
