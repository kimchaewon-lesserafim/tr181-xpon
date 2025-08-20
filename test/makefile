PKG_CONFIG_LIBDIR := /usr/lib/pkgconfig:/lib/pkgconfig:/usr/lib/x86_64-linux-gnu/pkgconfig:$(PKG_CONFIG_LIBDIR)
MACHINE = $(shell $(CC) -dumpmachine)
SUBDIRS := $(wildcard test_xpon_*)
OBJDIR = ../output/$(MACHINE)/coverage
COVERREPORT = report
INSTALL = $(shell which install)

mod_xpon_dummy:
	make -C mod_xpon_dummy
	$(INSTALL) -m 0644 ../output/$(MACHINE)/mod-xpon-dummy/mod-xpon-dummy.so /tmp

run: $(OBJDIR)/ mod_xpon_dummy
	@for dir in $(SUBDIRS); do make -C $$dir $@  || exit -1; done

clean: 
	rm -rf $(OBJDIR)
	find -name "run_test" -delete

coverage: $(OBJDIR)/$(COVERREPORT)/
	@cd $(OBJDIR) && \
	for i in $$(find . -type f -iname "*.o" | grep -v test_ | grep -v common); do \
		gcov -c -b -f --long-file-names --preserve-paths $$i > /dev/null; \
    done
	@cd $(OBJDIR) && for i in $$(find . -name "*.h.gcov"); do rm $$i > /dev/null; done
	cd $(OBJDIR) && gcovr -k -p -r ../../.. -s -g --html --html-details -o ./$(COVERREPORT)/index.html
	cd $(OBJDIR) && gcovr -k -p -r ../../.. -s -g | tee ./$(COVERREPORT)/gcovr_summary.txt

$(OBJDIR)/:
	mkdir -p $@

$(OBJDIR)/$(COVERREPORT)/:
	mkdir -p $@

.PHONY: run clean coverage mod_xpon_dummy
