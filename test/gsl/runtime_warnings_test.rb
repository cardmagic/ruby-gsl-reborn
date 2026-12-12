require 'test_helper'
require 'open3'
require 'rbconfig'

class RuntimeWarningsTest < GSL::TestCase
  def test_require_gsl_emits_no_allocator_warnings
    omit 'allocator warnings start in Ruby 3.2' if RUBY_VERSION < '3.2'

    lib = File.expand_path('../../lib', __dir__)
    script = <<~RUBY
      require "gsl"
      GSL::Vector.alloc(3)
      GSL::Matrix.alloc(2, 2)
      GSL::SpMatrix.alloc(2, 2) if defined?(GSL::SpMatrix)
      GSL::Matrix::Complex.alloc(2, 2)
      GSL::Complex.alloc(1, 2)
      GSL::Rng.alloc
      GSL::BSpline.alloc(4, 4)
      GSL::Interp.alloc("linear", 4)
    RUBY
    out, status = Open3.capture2e(RbConfig.ruby, '-w', "-I#{lib}", '-e', script)
    assert status.success?, out
    refute_match(/Data_Wrap_Struct|undefining the allocator/, out)
  end
end
