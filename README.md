# tr181-xpon

## Abbreviations

| Abbreviation | Meaning    |
|--------------|------------|
| DM           | data model |

## Howto test in a docker container

Follow instructions on [Ambiorix getting started](https://gitlab.com/prpl-foundation/components/ambiorix/tutorials/getting-started) to create a container, and build and install the Ambiorix framework.

Also compile and install `mod_sahtrace`. Clone the repo somewhere in the folder shared between the host and the container:

```
git clone git@gitlab.com:prpl-foundation/components/core/modules/mod_sahtrace.git
```

Compile and install it in a non-root container shell:

```
cd mod_sahtrace
make
sudo -E make install
```

For some vendor modules `mod_dmstats` is required. Clone the repo somewhere in the folder shared between the host and the container:

```
git clone git@gitlab.com:prpl-foundation/components/core/modules/mod_dmstats.git
```

Compile and install it in a non-root container shell:

```
cd mod_dmstats
make
sudo -E make install
```

Make sure that the following config variable is defined at the end in `makefile.inc` to enable the netdev interface statistics:
```
CONFIG_SAH_AMX_TR181_XPON_USE_NETDEV_COUNTERS=y
```


Check out [tr181-xpon](https://gitlab.com/prpl-foundation/components/core/plugins/tr181-xpon) and an XPON vendor module somewhere in the workspace shared between the container and the host. Choose a vendor module which can be tested in a container.

Because the container does not install netmodel, remove following lines from `odl/tr181-xpon.odl`:

```
requires "NetModel.";
import "mod-netmodel.so" as "${mod_name}";
    entry-point mod_nm.mod_netmodel_main;
```

If you want to run `tr181-xpon` with more logging, set the trace level of the zones `xpon` and `module` in `odl/tr181-xpon.odl` to 500:

```
    trace-zones = {
        "xpon" = 500,
        "module" = 500,
        "nm_populate" = 200
    };
```

:warning: Avoid committing `odl/tr181-xpon.odl` with those changes.

All next steps must be done in the container. Compilation can be done in a shell without root permissions. The other steps must be done in a shell with root permissions.

In the container, compile and install `tr181-xpon` and the vendor module: in the top level folder of each, run `make` and `sudo -E make install`.

Ensure the folder with the vendor modules, `/usr/lib/amx/tr181-xpon/modules`, has only 1 vendor module: `tr181-xpon` will load the single vendor module from that folder.

In a shell with root permissions, run following commands:

```
rm -f /var/log/messages; syslog-ng
ubusd  &
tail -f /var/log/messages
```

In another shell with root permissions, start `tr181-xpon`:

```
tr181-xpon
```

The `tr181-xpon` process should start and load the single vendor module. You can query the XPON DM in another shell, e.g. with `ubus-cli`:

```
ubus-cli "XPON.?"
```

If you also want to see the protected paramaters, run:

```
ubus-cli "protected;XPON.?"
```

Or start `ubus-cli` and run the following commands in the cli:

```
$ ubus-cli
> protected
> XPON.?
```

The DM should show the vendor module `tr181-xpon` loaded, and whether there was an error or not, e.g.:

```
XPON.ModuleName=mod-xpon-prpl
XPON.ModuleError=0
```

To query the trace levels, run following command in `ubus-cli`:

```
XPON.list_trace_zones()
```

This should give output which looks as follows:

```
 >  XPON.list_trace_zones()
XPON.list_trace_zones() returned
[
    {
        module = 200,
        xpon = 200
    }
]
```

To change the trace zone levels:

```
XPON.set_trace_zone(zone=xpon,level=500)
XPON.set_trace_zone(zone=module,level=500)
```

It depends on the vendor module which next steps you can test. If the vendor module created one instance of `XPON.ONU`, e.g. `XPON.ONU.1`, it normally should be possible to enable the ONU:

```
XPON.ONU.1.Enable=1
```

