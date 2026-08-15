

$fn=64;

dBase = 12;
dFuro = 5;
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


