

/* versão 1 pedestal torto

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

*/



xBase = 10;
yBase = 10;
hBase = 2;

xPeh = 2;
yPeh = 9.8;

rotate([90,0,0]){ //rotação para impressão
    
    translate([2, 0, 0])
    cube([xBase,yBase, hBase ]);

    translate([10/2 - xPeh/2,0,hBase])
    cube([xPeh, yBase, yPeh ]);

    translate([7.8, 0, -4])
    rotate([0,-45,0])
    translate([0, 0, 12])
    cube([10, yBase, hBase ]);
}
    
