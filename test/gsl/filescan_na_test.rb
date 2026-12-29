require 'test_helper'
require 'tmpdir'

# GSL::Vector.filescan_na parses each field of a data file with
# str_scan_double in ext/gsl_native/common.c, which must not let an
# arbitrarily long token overflow its fixed buffer. The method is
# registered only when NArray support is compiled in, so these checks
# are omitted without it, like the other NArray-gated tests.
class FilescanNaTest < GSL::TestCase
  def setup
    omit 'NArray support not compiled in' unless GSL.have_narray?
  end

  def test_filescan_na_parses_normal_tokens
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'cols.dat')
      File.write(name, "1 2\n3 4\n")
      a, b = GSL::Vector.filescan_na(name)
      assert_equal [1.0, 3.0], a.to_a
      assert_equal [2.0, 4.0], b.to_a
    end
  end

  def test_filescan_na_rejects_overlong_token
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'long.dat')
      File.write(name, "1 2\n" + ('9' * 400) + " 4\n5 6\n")
      err = assert_raises(ArgumentError) { GSL::Vector.filescan_na(name) }
      assert_match(/too long/, err.message)
    end
  end

  def test_filescan_na_error_path_releases_the_file_and_buffer
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'bad.dat')
      File.write(name, "1 2\n" + ('9' * 400) + " 4\n5 6\n")
      # One failing call first so lazy loading cannot skew the fd count.
      assert_raises(ArgumentError) { GSL::Vector.filescan_na(name) }
      before = open_file_descriptors
      50.times do
        assert_raises(ArgumentError) { GSL::Vector.filescan_na(name) }
      end
      # The overlong-token raise longjmps out of the row loop, so without
      # rb_ensure cleanup every failed call would leak its FILE handle.
      assert_equal before, open_file_descriptors,
                   'filescan_na leaked file descriptors on the error path'
    end
  end

  def test_filescan_na_accepts_the_longest_token_that_fits
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'max.dat')
      File.write(name, ('9' * 255) + " 2\n")
      a, b = GSL::Vector.filescan_na(name)
      assert_operator a[0], :>, 1e250
      assert_equal [2.0], b.to_a
    end
  end

  private

  def open_file_descriptors
    if Dir.exist?('/proc/self/fd')
      Dir.glob('/proc/self/fd/*').size
    else
      Dir.glob('/dev/fd/*').size
    end
  end
end