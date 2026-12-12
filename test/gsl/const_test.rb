require 'test_helper'

class ConstTest < GSL::TestCase

  def test_speed_of_light
    c   = GSL::CONST::MKSA::SPEED_OF_LIGHT
    eps = GSL::CONST::MKSA::VACUUM_PERMITTIVITY
    mu  = GSL::CONST::MKSA::VACUUM_PERMEABILITY

    assert_rel c, 1.0 / GSL.sqrt(eps * mu), 1e-6, 'speed of light (mks)'
  end

  def test_light_year
    ly = GSL::CONST::CGSM::LIGHT_YEAR
    c  = GSL::CONST::CGSM::SPEED_OF_LIGHT
    day = GSL::CONST::CGSM::DAY
    # Older GSL used the tropical year (365.2425 days). GSL 2.8+ uses the
    # Julian year (365.25 days). Either definition is a light-year.
    candidates = [365.2425, 365.25].map { |days| c * days * day }
    assert candidates.any? { |expected| (ly - expected).abs <= 1e-6 * expected.abs },
      'light year (cgs) (%g observed)' % ly
  end

  def test_kilo
    micro = GSL::CONST::NUM::MICRO
    mega  = GSL::CONST::NUM::MEGA
    kilo  = GSL::CONST::NUM::KILO

    assert_rel mega / kilo, 1 / (micro * kilo), 1e-10, 'kilo (mega/kilo, 1/(micro*kilo))'
  end

end
