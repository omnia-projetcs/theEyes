// Spherical enclosure for the Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN V2.
// Device coordinates: screen plane Y=0, cylinder axis along Y, table Z=0.
part = "assemblage"; // [assemblage:Assembly, avant:Front shell, arriere:Rear shell, pied:Base]

/* [Dimensions in mm] */
case_diameter = 58;
case_depth = 51.1;
case_clearance = 0.65;
glass_diameter = 50;
glass_clearance = 0.65;

/* [Hidden] */
$fn = 96;
eps = 0.025;
eye_radius = 43;
axis_z = 49;
equator = 24;
seam = 0.35;
front_joint = equator-seam/2;
rear_joint = equator+seam/2;
nose = -8.2;
back = 56;
wall = 2.5;
front_length = equator-nose;
seat_depth = 2.5;
pocket_r = (glass_diameter+glass_clearance)/2;
view_r = 23.9;
seat_z = front_length-seat_depth;
floor_z = 8.5;
case_r = case_diameter/2;
sleeve_inner = case_r+case_clearance/2;
sleeve_outer = case_r+3;
rear_stop = case_depth+0.55;
mount_x = 11;
front_mount_y = 20.5;
rear_mount_y = 28.8;
channel_width = 12;
clip_angles = [45, 135];

assert(case_diameter >= 56 && case_diameter <= 59, "Designed for the nominal Ø58 mm BOX enclosure");
assert(rear_stop < back-2, "Allow at least 2 mm of clearance behind the enclosure");
assert(glass_diameter/2 > view_r+0.4 && pocket_r+1.5 < sqrt(eye_radius*eye_radius-front_length*front_length),
       "Glass diameter is outside the ledge's supported range");

function sphere_r(r, axial) = sqrt(r*r-axial*axial);

module rounded_rect(w, h, r) {
    hull() for (x = [-w/2+r,w/2-r], y = [-h/2+r,h/2-r])
        translate([x,y]) circle(r=r,$fn=32);
}

module along_y(x, y, z) {
    translate([x,y,z]) rotate([-90,0,0]) children();
}

module on_front_joint() {
    translate([0,front_joint,axis_z]) rotate([90,0,0]) children();
}

module on_rear_plane() {
    translate([0,back,axis_z]) rotate([90,0,0]) children();
}

module above_foot() {
    intersection() {
        children();
        translate([-eye_radius-1,nose-2,floor_z]) cube([2*eye_radius+2,back-nose+4,2*eye_radius]);
    }
}

module front_shell() {
    // The conical inner surface can be laid down from the equatorial edge.
    z_limit = front_length-seam/2;
    ledge = seat_z-seam/2;
    outer = [for(i=[0:48]) let(h=z_limit*i/48) [sphere_r(eye_radius,h+seam/2),h]];
    bore = [for(i=[48:-1:0]) let(h=ledge*i/48)
        [min(sphere_r(eye_radius-wall,h+seam/2),view_r+ledge-h),h]];
    rim = [[pocket_r+0.65,z_limit], [pocket_r,z_limit-0.65], [pocket_r,ledge]];
    on_front_joint() rotate_extrude() polygon(concat(outer,rim,bore));
}

module rear_shell() {
    depth = back-rear_joint;
    delta = back-equator;
    start_radius = sphere_r(eye_radius,delta);
    outer = [for(i=[0:48]) let(h=depth*i/48)
        [min(sphere_r(eye_radius,delta-h),start_radius+h),h]];
    inside = [for(i=[48:-1:0]) let(h=2.5+(depth-2.5)*i/48)
        [sphere_r(eye_radius-wall,delta-h),h]];
    on_rear_plane() rotate_extrude() polygon(concat(outer,inside,[[23,2.5],[23,0]]));
}

module sleeve() {
    // Seat the speaker rim and leave a Ø46 mm acoustic opening to the rear.
    depth = back-rear_joint;
    delta = back-equator;
    start_radius = sphere_r(eye_radius,delta);
    outer = [for(i=[0:48]) let(h=depth*i/48)
        [min(sleeve_outer,sphere_r(eye_radius,delta-h)-0.12,start_radius+h-0.12),h]];
    bore = [[sleeve_inner,depth],[sleeve_inner,back-rear_stop],[23,back-rear_stop],[23,0]];
    on_rear_plane() rotate_extrude() polygon(concat(outer,bore));
}

module in_clip_position() {
    for (angle=clip_angles) translate([0,0,axis_z]) rotate([0,-angle,0]) children();
}

module spring_clips() {
    // Hooks engage the original front rim, outside the visible display.
    in_clip_position() translate([0,0,-4]) linear_extrude(8) polygon([
        [case_r+0.55,28], [case_r+0.5,9], [case_r+0.5,0.55],
        [case_r-1.05,-1.05], [case_r-1.05,-1.4], [case_r+0.1,-2.6],
        [case_r+2.35,-2.6], [case_r+2.65,-0.5], [case_r+2.8,9],
        [case_r+2.9,28]
    ]);
}

module clip_reliefs() {
    in_clip_position() translate([case_r-2.8,-2.9,-4.65]) cube([6.2,27.0,9.3]);
}

module usb_well() {
    translate([0,8.5,-eps]) linear_extrude(23) rounded_rect(22,16,3);
}

module rear_cable_path() {
    // The elbow faces rearward. The cable descends before it leaves the foot.
    translate([-channel_width/2,0,0]) rotate([90,0,90]) linear_extrude(channel_width)
        polygon([[6,-eps],[back+3,-eps],[back+3,6.5],[41,6.5],[32,9.3],
                 [24,14.7],[19,17.5],[12,18],[6,17.5]]);
}

module foot_channel() {
    half_width = channel_width/2;
    intersection() {
        rear_cable_path();
        // Beveled shoulders shorten the bridges when the foot prints flat.
        translate([0,back+4,0]) rotate([90,0,0]) linear_extrude(back+5)
            polygon([[-half_width,-eps],[half_width,-eps],[half_width,4.8],
                     [3.2,floor_z+eps],[-3.2,floor_z+eps],[-half_width,4.8]]);
    }
}

module side_openings() {
    // The right window exposes both controls and the adjacent microphone.
    translate([25,8.35,axis_z]) rotate([90,0,90])
        linear_extrude(eye_radius) rounded_rect(19,34,5);
    // The second microphone faces the lower left side of the front module.
    translate([-eye_radius-1,8.35,axis_z-10]) rotate([90,0,90])
        linear_extrude(19) rounded_rect(11,21,4);
}

module mounting_boss(y, joint) {
    // The wider screw pads straddle the cable passage inside the globe.
    intersection() {
        translate([0,equator,axis_z]) sphere(r=eye_radius-0.1,$fn=64);
        hull() {
            translate([0,y,floor_z-eps]) linear_extrude(7.5) rounded_rect(2*mount_x+8.8,8.8,2);
            translate([0,joint,floor_z-eps]) linear_extrude(4.5) rounded_rect(2*mount_x+6,0.08,0.025);
        }
    }
}

module fastener_holes(y) {
    for (x=[-mount_x,mount_x]) {
        translate([x,y,floor_z-eps]) cylinder(d=3.45,h=8,$fn=36);
        translate([x,y,floor_z+4.4]) rotate([0,0,30]) cylinder(d=6.55,h=3.5,$fn=6);
    }
}

module front() {
    difference() {
        above_foot() union() {
            front_shell();
            intersection() {
                mounting_boss(front_mount_y,front_joint);
                translate([-20,nose,floor_z-eps]) cube([40,front_joint-nose,10]);
            }
        }
        clip_reliefs();
        usb_well();
        rear_cable_path();
        side_openings();
        fastener_holes(front_mount_y);
    }
}

module rear() {
    difference() {
        above_foot() union() {
            rear_shell();
            sleeve();
            spring_clips();
            intersection() {
                mounting_boss(rear_mount_y,rear_joint);
                translate([-20,rear_joint,floor_z-eps]) cube([40,back-rear_joint,10]);
            }
        }
        rear_cable_path();
        fastener_holes(rear_mount_y);
    }
}

module foot() {
    difference() {
        translate([0,equator,0]) {
            linear_extrude(floor_z-1.2) scale([1,0.94]) circle(d=60);
            translate([0,0,floor_z-1.2-eps]) linear_extrude(1.2+eps,scale=0.96)
                scale([1,0.94]) circle(d=60);
        }
        usb_well();
        foot_channel();
        for (x=[-mount_x,mount_x], y=[front_mount_y,rear_mount_y]) {
            translate([x,y,-eps]) cylinder(d=3.55,h=floor_z+2*eps,$fn=36);
            translate([x,y,-eps]) cylinder(d=6.3,h=2.85,$fn=48);
        }
    }
}

module mock_cabochon() {
    height = 12; // Illustrative dome height for the assembly preview.
    r = (pow(glass_diameter/2,2)+height*height)/(2*height);
    translate([0,nose+seat_depth,axis_z]) rotate([90,0,0]) intersection() {
        cylinder(d=glass_diameter,h=height);
        translate([0,0,height-r]) sphere(r=r);
    }
}

module mock_hardware() {
    color("#262E35") along_y(0,0.25,axis_z) cylinder(d=case_diameter,h=case_depth);
    color("#142238") along_y(0,0.18,axis_z) cylinder(d=46.08,h=0.08);
    for (z=[axis_z-7,axis_z+7]) color("#727A89") translate([27.5,8.35,z])
        rotate([0,90,0]) linear_extrude(1.35) rounded_rect(6.7,5.5,1.3);
    color([0.52,0.76,0.90,0.34]) mock_cabochon();
}

if (part=="avant") {
    rotate([-90,0,0]) translate([0,-front_joint,-axis_z]) front();
} else if (part=="arriere") {
    rotate([-90,0,0]) translate([0,-back,-axis_z]) rear();
} else if (part=="pied") {
    foot();
} else if (part=="assemblage") {
    color("#DEDCD2") front();
    color("#DEDCD2") rear();
    color("#617477") foot();
    mock_hardware();
} else {
    assert(false,str("Unknown part ",part));
}
