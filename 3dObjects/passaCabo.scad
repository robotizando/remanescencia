

$fn=64;

dBase = 15;
dFuro = 8;
hBase = 1.0;

dCorpo = dFuro + 3;
hCorpo = 5;

difference(){
    cylinder(r=dBase/2, h=hBase);
    cylinder(r=dFuro/2, h=hBase);
}

difference(){
    cylinder(r=dCorpo/2, h=hCorpo);
    cylinder(r=dFuro/2, h=hCorpo);
}


