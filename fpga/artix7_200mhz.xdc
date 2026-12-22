# Primary core clock target for Artix-7 (out-of-context synthesis).
create_clock -name aclk -period 5.000 [get_ports aclk]
