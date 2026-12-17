module rounded_cube( x, y, z, r)
{
    translate([-x/2+r,-y/2+r,-z/2])
    linear_extrude(height=z)
    minkowski() 
    {
        square([x-2*r,y-2*r],true);
        translate([x/2-r,y/2-r,0])
        circle(r, $fn=60);

    }
}

union() {
    difference() {
        union() {
            translate([0,0,3]) difference() {
                rounded_cube(74.5,87,31.5,2);
                translate([0,0,-2.01/2]) cube([70.5,83,30],center=true);
            }
            translate([64-70/2,-(67-83/2),15]) cylinder(h=3,d=5,$fn=50);
            translate([10-70/2,-(20-83/2),15]) cylinder(h=3,d=18,$fn=50);
        }
        translate([64-70/2,-(67-83/2),0]) cylinder(h=20,d=3.0,$fn=50);
        translate([10-70/2,-(20-83/2),0]) cylinder(h=20,d=10.5,$fn=50);
        translate([43.2-70/2,-(29.9-83/2),0]) cylinder(h=20,d=4.2,$fn=50);
        translate([43.2-70/2,-(34.9-83/2),0]) cylinder(h=20,d=3.2,$fn=50);
        for (i=[0:3])
            translate([16.51-70/2+i*12.7,-40,-13+6.5]) cube([10.6,10,13.4],center=true);
        translate([35,83/2-38.1,-13+6.5]) cube([10,10.6,13.4],center=true);
        translate([35,83/2-20.3,-13+6.5]) cube([10,20.6,13.4],center=true);
    }
    difference() {
        union() {
            translate([70.5/2-4,83/2-4,5.2]) cube([8,8,27],center=true);
            translate([-70.5/2+4,-83/2+4,5.2]) cube([8,8,27],center=true);
            translate([70.5/2-4,-83/2+4,5.2]) cube([8,8,27],center=true);
            translate([-70.5/2+4,83/2-4,5.2]) cube([8,8,27],center=true);
        }

        translate([70.5/2-4.5,83/2-4.5,-9.4]) cylinder(h=6,d=4,$fn=50);
        translate([-70.5/2+4.5,-83/2+4.5,-9.4]) cylinder(h=6,d=4,$fn=50);
        translate([70.5/2-4.5,-83/2+4.5,-9.4]) cylinder(h=6,d=4,$fn=50);
        translate([-70.5/2+4.5,83/2-4.5,-9.4]) cylinder(h=6,d=4,$fn=50);
    }
}


translate([0,0,-20]) union() {
    difference() {
        union() {
            rounded_cube(74.5,87,2,2);
            translate([70.5/2-4,83/2-4,2.3]) cube([7.7,7.7,2.8],center=true);
            translate([-70.5/2+4,-83/2+4,2.3]) cube([7.7,7.7,2.8],center=true);
            translate([70.5/2-4,-83/2+4,2.3]) cube([7.7,7.7,2.8],center=true);
            translate([-70.5/2+4,83/2-4,2.3]) cube([7.7,7.7,2.8],center=true);
            for (i=[0:3])
                translate([16.51-70/2+i*12.7,-87/2+1,3.1]) cube([10.2,2,4.2],center=true);
            translate([74.5/2-1,83/2-38.1,3.1]) cube([2,10.2,4.2],center=true);
            translate([74.5/2-1,83/2-20.3,3.1]) cube([2,20.2,4.2],center=true);
        }
    
    translate([70.5/2-4.5,83/2-4.5,-2]) cylinder(h=8,d=3.5,$fn=50);
    translate([-70.5/2+4.5,-83/2+4.5,-2]) cylinder(h=8,d=3.5,$fn=50);
    translate([70.5/2-4.5,-83/2+4.5,-2]) cylinder(h=8,d=3.5,$fn=50);
    translate([-70.5/2+4.5,83/2-4.5,-2]) cylinder(h=8,d=3.5,$fn=50);
    }
}



/*
difference() {
    cylinder(h=10,d=5.2,$fn=50);
    translate([0,0,1]) cylinder(h=10,d=2.7,$fn=50);
}
*/