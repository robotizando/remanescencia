

xBase = 10;
yBase = 10;
hBase = 3;

xPlaca = 3;
yPlaca = 20;


rotate([90,0,0]){ //rotação para impressão

    cube([xBase,yBase, hBase ]);

    translate([0,0,3])
    rotate([0,45,0])
    cube([xPlaca, yBase, yPlaca ]);
    
}