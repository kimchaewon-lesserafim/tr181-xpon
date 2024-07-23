#!/bin/sh

# shellcheck disable=SC1091 # Do not follow sourced files
. /usr/lib/amx/scripts/amx_init_functions.sh

name="tr181-xpon"
datamodel_root="XPON"
proxypath="Device.XPON."

tr181_mapping_register(){
    ubus -t 60 wait_for ProxyManager
    ubus call ProxyManager register "{'proxy' : '$proxypath','real' : '${datamodel_root}.'}"
}

tr181_mapping_unregister(){
    ubus call ProxyManager unregister "{'proxy' : '$proxypath','real' : '${datamodel_root}.'}" 
}

# tr181-xpon no longer uses /etc/config/tr181-xpon for persistency. It uses 
# /cfg/pcm/tr181-xpon. Remove the folder /etc/config/tr181-xpon if it exists.
persistency_migration_cleanup(){
    if [ -d /etc/config/tr181-xpon ]; then
        rm -rf /etc/config/tr181-xpon
    fi
}

case $1 in
    boot)
        persistency_migration_cleanup
        tr181_mapping_register &
        process_boot ${name} -D
        ;;
    start)
        persistency_migration_cleanup
        tr181_mapping_register &
        process_start ${name} -D
        ;;
    stop)
        process_stop ${name}
        device_proxy_unregister
        ;;
    shutdown)
        process_shutdown ${name}
        device_proxy_unregister
        ;;
    restart)
        $0 stop
        $0 start
        ;;
    debuginfo)
        process_debug_info ${datamodel_root}
        ;;
    *)
        echo "Usage : $0 [start|boot|stop|shutdown|debuginfo|restart]"
        ;;
esac
