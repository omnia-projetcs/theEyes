// Bob, Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN V2.
// In use: +X to the viewer's right, +Y towards the speaker, table at Z=0.
part = "impression"; // [impression:One-piece print, assemblage:Upright preview]

layout = "ogre"; // [ogre:Ogre feet, centre:Centred upright, decale:Left upright]

/* [Dimensions in mm] */
case_diameter = 58;
case_clearance = 0.8;  // diametral
glass_diameter = 50;
glass_clearance = 0.65; // diametral

/* [Hidden] */
$fn = 120;
eps = 0.03;
back = 51.1;
tilt = 45;
ogre = layout=="ogre";
// Half the 1.2 mm axial travel lets the lower speaker rim settle on the table.
settle = ogre ? 0.6 : 0;
screen_height = ogre ? (back+settle+case_diameter/2)/sqrt(2) : 150;
plug_length = 25; // exposed length of the straight USB-C plug
port_depth = 9;
clip_angle = ogre ? -42 : 0;
bore = (case_diameter+case_clearance)/2;
seat = (glass_diameter+glass_clearance)/2;
view = 23.9;
ledge_y = -6;
front = ledge_y-2.5;
button_y = 8.8;
slot_floor = -43.2;
offset = layout=="decale";
post_x = offset ? -64 : 0;
turn_y = 42;  // start the lateral bend below the roots of the clips
lead_y = offset ? (turn_y+16-36)/sqrt(2) : 5.5;
cross_z = screen_height-(turn_y+16+36)/sqrt(2);
bend_z = screen_height-36*sqrt(2)-lead_y-17*(sqrt(2)-1);
lead_start = lead_y-17*(1-cos(tilt));

assert(ogre || offset || layout=="centre", "Unknown stand");
assert(bore >= 29.25 && bore <= 29.8, "Check the BOX diameter and clearance");
assert(glass_diameter/2 >= view+0.7 && seat <= 26, "Check glass overlap and rim");

// Head coordinates: display at Y=0, speaker towards +Y, port towards -Z.
module tilted() {
    translate([0,0,screen_height]) rotate([-tilt,0,0]) children();
}

module along_y() {
    rotate([-90,0,0]) children();
}

// Closed loft of cross sections with a consistent vertex count and winding.
module loft(rings, curved_caps=false) {
    n = len(rings[0]);
    last = (len(rings)-1)*n;
    sides = [for (k=[0:len(rings)-2], i=[0:n-1])
        let(a=k*n+i,b=k*n+(i+1)%n) each [[a,a+n,b+n],[a,b+n,b]]];
    caps = curved_caps ? [for (i=[1:n-2])
        each [[0,i,i+1],[last,last+i+1,last+i]]] :
        [[for (i=[0:n-1]) i], [for (i=[n-1:-1:0]) last+i]];
    polyhedron([for (ring=rings) each ring], concat(sides,caps), convexity=10);
}

// Head sections [height, X centre, half width, front Y, rear Y, exponent].
// Short chin spanning the two insteps, with a skirt over the plug.
profile = ogre ? [
    [96,0,16,-38.5,15,2.5], [100,0,26,-40.7,31,2.4],
    [104,0,32.7,-41,42,2.6], [109,0,35,-39.4,53,2.55],
    [115,0,36.4,-36.9,58,2.65], [122,0,36.7,-34,61.5,2.65]
] : [
    [77,0,4,0,9,2], [79,0,12,-7,14,2], [83,0,19,-15,23,2.1],
    [90,0,25.9,-25,32.5,2.25],
    [98,0,31,-30,41,2.45], [106,0,34.8,-33,50,2.6],
    [114,0,36.4,-34.8,57.5,2.65], [122,0,36.7,-34,61.5,2.65]
];
crown = [
    [130,0,36,-30.8,62,2.6], [138,0,35,-29,61.5,2.5],
    [146,0,34,-28,60,2.45], [154,0,33.4,-26,58,2.4],
    [162,0,31.8,-21,53,2.35], [169,0,27,-14,46,2.3],
    [175,0,20,-5,37,2.25], [179,0,13,4,28,2.15],
    [181,0,7,10,22,2], [181.7,0,2,14,18,2]
];

function curve(rows,i,t) = let(
    a=rows[max(i-1,0)], b=rows[i], c=rows[i+1],
    d=rows[min(i+2,len(rows)-1)])
    (2*b+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t*t*t)/2;

function power(v,e) = sign(v)*pow(abs(v),2/e);
function skin(s,a) = [s[1]+s[2]*power(cos(a),s[5]),
    (s[3]+s[4]+(s[4]-s[3])*power(sin(a),s[5]))/2, s[0]];

module envelope() {
    rows=concat(profile,crown);
    steps=4;
    loft([for (j=[0:steps*(len(rows)-1)])
        let(i=min(floor(j/steps),len(rows)-2),s=curve(rows,i,j/steps-i))
        [for (a=[0:3:357]) skin(s,a)]]);
}

// The foot sections grow from two flat soles. Each row gives the Y coordinate,
// centre X, half-width, height and height of the widest part of the arch.
sole = [
    [-48,18,4,6,3],[-46.5,18.5,8,9.7,4.7],[-42,20,12,11.8,5.5],
    [-34,22,16,12.8,5.4],[-28,22.5,16.3,13.3,5.4],
    [-22,22.7,15.4,14.4,5.7],[-13,23.1,14.4,15.5,5.7],
    [-2,24,13.1,15,5.4],[7,25,11.9,14.6,5.1],
    [14,26.5,10.5,13,5],[20,28.5,9.3,12.1,4.7],
    [27,30.5,7.9,11.5,4.4],[33,31.7,6.6,10.5,4.1],
    [39,32.5,5.8,8.2,3.8],[43,32.8,5.1,5.7,2.8],
    [45.6,33,3.9,3.5,1.8],[46.6,33,2.1,2.45,1.2]
];

function sole_section(s) = let(y=s[0],x=s[1],w=s[2],h=s[3],b=s[4])
    concat([[x-w*0.81,y,0], [x-w*0.92,y,b*0.32], [x-w*0.98,y,b*0.66]],
        [for (a=[180:-6:0]) [x+w*cos(a),y,b+(h-b)*sin(a)]],
        [[x+w*0.98,y,b*0.66], [x+w*0.92,y,b*0.32], [x+w*0.81,y,0]]);

module ogre_foot() {
    steps=3;
    loft([for (j=[0:steps*(len(sole)-1)])
        let(i=min(floor(j/steps),len(sole)-2))
        sole_section(curve(sole,i,j/steps-i))]);
    toe(11.0,-39.7,8.5,12.5,15.9,6);
    toe(24.3,-39.2,7.7,12,14.3,13);
    toe(35.3,-33.5,6.4,10.5,12.3,22);
}

module toe(x,y,w,d,h,a) {
    translate([x,y,0]) rotate(a) scale([w,d,h]) {
        rotate_extrude($fn=60) polygon(concat(
            [[0,0],[0.78,0],[0.88,0.09],[0.95,0.18],[0.99,0.29]],
            [for (t=[0:6:90]) [cos(t),0.4+0.6*sin(t)]]));
        // A low rounded nail follows the toe, with no free edge.
        loft([for (k=[[1,-0.05],[1,0.023],[0.94,0.052],[0.84,0.068],
                        [0.61,0.074],[0.32,0.077],[0.08,0.078]])
            [for (q=[0:10:350]) nail(q,k[0],k[1])]], curved_caps=true);
    }
}

function nail(q,k,lift) = let(
    u=0.61*k*power(cos(q),2.85),
    a=46-22*k*power(sin(q),2.85),
    r=sqrt(1-u*u)+lift)
    [u,-sin(a)*r,0.4+0.6*r*cos(a)];

module foot() {
    translate([post_x*0.4,6,0]) scale([offset ? 1.43 : 1.1,1,1]) rotate_extrude() polygon([
        [0,0], [49,0], [50,1.3], [50,2], [51.8,4.6], [52,5.2],
        [51.8,5.9], [51,6.6], [49,7.3], [44,8], [36,8.6], [0,9]
    ]);
}

module rounded_bar(w,d,r) {
    hull() for (x=[-w/2+r,w/2-r], y=[-d/2+r,d/2-r])
        translate([x,y]) circle(r=r,$fn=32);
}

module upright() {
    yc=12;
    top=offset ? 65 : 95;
    translate([post_x,yc,0]) {
        hull() {
            translate([0,0,5]) linear_extrude(2) rounded_bar(32,34,10);
            translate([0,0,15]) linear_extrude(2) rounded_bar(24,28,8);
        }
        translate([0,0,15]) linear_extrude(top-15) rounded_bar(24,28,8);
    }
    if (offset) {
        // A quarter turn keeps the same solid section throughout the elbow.
        translate([post_x+24,yc,top]) rotate([90,0,180])
            rotate_extrude(angle=90) translate([24,0]) rounded_bar(24,28,8);
        translate([post_x+24,yc,top+24]) rotate([90,0,90])
            linear_extrude(32) rounded_bar(28,24,8);
    }
}

module trim() {
    // Roll the front edge into the glass seat and leave the chin intact.
    along_y() rotate_extrude() polygon([
        [0,-35], [65,-35], [65,3], [45,-3.65], [37,-6],
        [32,-7.5], [29,-8.25], [27.5,front], [0,front]
    ]);
    // The ogre carries the clip roots higher to clear the speaker contact point.
    translate([-60,0,0]) rotate([90,0,90]) linear_extrude(120) polygon(ogre ? [
        [back,60],[back,-5.5],[58.6,-8.5],[65,-30],[105,-40],[110,60]
    ] : [
        [back,60],[back,-19.5],[58.6,-24],[58.6,-34], [59,-38],
        [60.2,-42],[62.5,-46],[66,-50],[72,-54],[100,-64],[110,-64],[110,60]
    ]);
}

module socket() {
    // Extend the socket through the bend to clear the entire insertion path.
    // The flat annulus at ledge_y receives the cabochon from the front.
    along_y() rotate_extrude() polygon([
        [0,front-eps], [seat+0.65,front-eps], [seat,front+0.65],
        [seat,ledge_y], [view,ledge_y], [view,-4.1],
        [bore,0], [bore,back+40], [0,back+40]
    ]);
    // A pitched roof on the high side replaces the horizontal underside of the cone.
    intersection() {
        along_y() translate([0,0,-4.2]) cylinder(r=bore,h=4.5);
        translate([-32,-5,0]) cube([64,6,36]);
    }
    // A peaked internal arch closes a little at a time above the speaker.
    along_y() translate([0,0,-3.6]) linear_extrude(back+4)
        polygon([[-12,-26.5],[0,-32],[12,-26.5],[0,-23]]);
    // Thin side panels. The remaining arcs guide the case without touching
    // either button or the switch, including during insertion.
    // The shallow oval lead-in clears the raised switch at the rear edge.
    along_y() translate([0,0,2]) scale([30.9,27.9,1]) cylinder(r=1,h=back-1);
    for (a=[0,180]) along_y() rotate([0,0,a-30])
        rotate_extrude(angle=60) polygon([
            [bore-1,1], [bore,1], [31.1,4], [32,10], [33.3,24],
            [33.9,34], [33.7,40], [33.2,44], [bore-0.1,50], [bore-1,50]
        ]);
}

module controls() {
    // The short arch above each button closes progressively when printed upright.
    for (z=[-7,7]) translate([23,button_y,z])
        rotate([90,0,90]) linear_extrude(30) hull() {
            for (p=[-1.3,1.3]) translate([p,0]) circle(d=11.2,$fn=48);
            translate([-5.8,4.5]) circle(r=0.85,$fn=20);
        }
}

// Two curved cantilevers behind the speaker rim. Their sloped entry faces
// spread during insertion. The square shoulders arrest rearward movement.
module rear_clips() {
    for (side=[-1,1]) scale([side,1,1]) along_y() {
        rotate([0,0,clip_angle-5]) rotate_extrude(angle=64)
            polygon([[30.2,52.3],[32.1,52.3],[32.1,58.5],[30.2,58.5]]);
        rotate([0,0,clip_angle-4.8]) rotate_extrude(angle=9.6)
            polygon([[27.65,52.3],[30.5,52.3],[30.5,58.5],[30.1,58.5],[27.65,53.5]]);
    }
}

// The cable turns left under the device, then down along the rear of the post.
wire = concat(
    [for(a=[0:10:90]) [16*(cos(a)-1), (turn_y+16*sin(a)-36)/sqrt(2),
                        screen_height-(turn_y+36+16*sin(a))/sqrt(2)]],
    [for(a=[0:10:90]) [post_x+16-16*sin(a), lead_y, cross_z-16+16*cos(a)]]
);

module groove(p) {
    translate([p[0],p[1]-3.6,p[2]]) rotate([-90,0,0]) cylinder(r=3.6,h=75,$fn=24);
}

module elbow_path() {
    // The upright versions take a compact right-angle plug.
    tilted() translate([0,0,slot_floor]) linear_extrude(20) polygon([
        [-8.2,back+30], [-8.2,3.2], [-3.5,-1.5],
        [3.5,-1.5], [8.2,3.2], [8.2,back+30]
    ]);
    post_groove();
}

module post_groove() {
    if (offset) {
        for(i=[0:len(wire)-2]) hull() { groove(wire[i]); groove(wire[i+1]); }
    }
    end = offset ? cross_z-16 : bend_z;
    translate([post_x-3.6,lead_y,0]) rotate([90,0,90]) linear_extrude(7.2)
        polygon(concat([[65,3],[12,3],[7,4],[2,7],[-2,12],[-3.6,17],[-3.6,end]],
            offset ? [] : [[-5.5,end+7],[-10,end+13],[-18,end+20]],
            [[65,end+20]]));
}

// The cord turns sideways first, then turns back under the right sole.
// The two tangent arcs have the same radius. The first ends horizontal.
bend_r = 14;
bend_cos = 0.21; // tilt the first bend out of the vertical plane
bend_sin = sqrt(1-bend_cos*bend_cos);
tip = [0,(port_depth+settle-case_diameter/2-plug_length)/sqrt(2),
          (back-port_depth-plug_length)/sqrt(2)];
function dive(a) = tip+bend_r*[
    bend_sin*(1-cos(a)), (-sin(a)-bend_cos*(1-cos(a)))/sqrt(2),
    (-sin(a)+bend_cos*(1-cos(a)))/sqrt(2)];
flat_angle = atan2(1,bend_cos);
flat_start = dive(flat_angle);
sweep = atan2(bend_sin,-sqrt(2)*bend_cos);
function turn(a) = flat_start + bend_r*[
    cos(sweep-a)-cos(sweep),sin(sweep)-sin(sweep-a),0];
bend_end = turn(sweep);
// Pass around the contact point, then turn gently between the heels.
function inward(t) = [bend_end.x-6*(1-cos(180*t)),
                      bend_end.y+37+56*t,bend_end.z];
lead = concat([for(i=[0:10]) dive(flat_angle*i/10)],
              [for(i=[1:15]) turn(sweep*i/15)],
              [for(i=[0:16]) inward(i/16)],
              [[inward(1).x,72,bend_end.z]]);

module straight_path() {
    // The full plug slides in with the enclosure, through the rear opening.
    tilted() translate([0,0,-57.5]) linear_extrude(35)
        polygon([[-8.3,105],[-8.3,3.5],[-6.9,2.1],[6.9,2.1],[8.3,3.5],[8.3,105]]);
    // Open underside for feeding the flexible part as the display slides in.
    tilted() translate([-4.4,5,-90]) cube([8.8,104,37]);
    for(i=[0:len(lead)-2]) hull() for(j=[i,i+1]) {
        p=lead[j];
        // Bevel the roof to leave only a short bridge for the slicer.
        translate([p.x,p.y,-2]) cylinder(r=3.65,h=p.z+3.45,$fn=20);
        translate([p.x,p.y,p.z+3.75]) cylinder(r=1.35,h=0.1,$fn=16);
    }
    // Keep the raised controls clear of the heels throughout insertion.
    tilted() along_y() translate([0,0,50.2]) cylinder(r=30.25,h=55);
    // Clear the flexing arms and the rear rim at the heels.
    tilted() translate([-45,back,-5.5]) cube([90,55,60]);
}

module mock_straight() {
    tilted() translate([0,port_depth+settle,-case_diameter/2]) {
        color("#737D86") translate([-4.2,-1.3,-1]) cube([8.4,2.6,5]);
        color("#232A34") translate([-7,-5,-plug_length]) cube([14,10,plug_length]);
    }
    color("#232A34") for(i=[0:len(lead)-2]) hull() for(j=[i,i+1])
        translate(lead[j]) sphere(d=4.9,$fn=18);
}

module body() {
    difference() {
        union() {
            difference() {
                translate([0,0,screen_height-150]) envelope();
                tilted() trim();
            }
            if (ogre) {
                // Solid shoulders keep the clips rooted above the cable.
                tilted() for(side=[-1,1]) scale([side,1,1]) along_y()
                    rotate([0,0,12]) rotate_extrude(angle=10)
                    polygon([[29,47],[33.5,47],[33.5,56],[32,58.5],[29.8,58.5],[29,55]]);
                ogre_foot();
                mirror([1,0,0]) ogre_foot();
            } else {
                upright();
                foot();
            }
        }
        tilted() { socket(); controls(); }
        if (ogre) straight_path();
        else elbow_path();
    }
    tilted() rear_clips();
}

module mock_elbow() {
    tilted() {
        color("#737D86") translate([-4.2,7.5,-30]) cube([8.4,2.6,4]);
        color("#232A34") {
            translate([-7,3.8,-42]) cube([14,14,12.8]);
            translate([0,17,-36]) rotate([-90,0,0]) cylinder(d=8,h=8);
            translate([0,25,-36]) rotate([-90,0,0])
                cylinder(d=4.9,h=(offset ? turn_y : 36+lead_start*sqrt(2))-25,$fn=24);
        }
    }
    color("#232A34") {
        if (offset) {
            for (i=[0:len(wire)-2]) hull() for (j=[i,i+1])
                translate(wire[j]) sphere(d=4.9,$fn=16);
        } else {
            translate([0,lead_y-17,bend_z]) rotate([90,0,90])
                rotate_extrude(angle=45) translate([17,0]) circle(d=4.9,$fn=24);
        }
        translate([post_x,lead_y,21]) cylinder(d=4.9,h=(offset ? cross_z-16 : bend_z)-21,$fn=24);
        translate([post_x,lead_y+15,21]) rotate([90,180,90])
            rotate_extrude(angle=90) translate([15,0]) circle(d=4.9,$fn=24);
        translate([post_x,lead_y+15,6]) rotate([-90,0,0]) cylinder(d=4.9,h=64,$fn=24);
    }
}

module hardware() {
    along_y() {
        color("#202734") cylinder(d=case_diameter,h=back);
        color("#0A1520") translate([0,0,-0.1]) cylinder(d=46.08,h=0.1);
        for (a=[-14,14]) color("#737D86") rotate([0,0,a])
            translate([27,-3.5,button_y-2.5]) cube([2.5,7,5]);
        // The dome height is illustrative. Only its flat face touches the seat.
        h = 12;
        r = (pow(glass_diameter/2,2)+h*h)/(2*h);
        color([0.6,0.87,1,0.35]) translate([0,0,ledge_y]) intersection() {
            translate([0,0,r-h]) sphere(r=r);
            translate([0,0,-h]) cylinder(d=glass_diameter,h=h);
        }
    }
}

if (part=="impression") {
    body();
} else if (part=="assemblage") {
    color("#8BC7AE") body();
    tilted() translate([0,settle,0]) hardware();
    if (ogre) mock_straight();
    else mock_elbow();
} else {
    assert(false,str("Unknown part ",part));
}
